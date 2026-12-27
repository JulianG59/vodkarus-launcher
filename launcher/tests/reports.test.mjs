import assert from 'node:assert/strict'
import test from 'node:test'
import { Script } from 'node:vm'
import ts from 'typescript'
import { launcherScript, modules } from './launcher-source.mjs'
import relay from '../../relay/worker.js'

const file = modules.find(m => m.fileName === 'reports.ts')
const script = new Script(launcherScript([...file.statements].filter(n => !ts.isImportDeclaration(n)).map(n => n.getText().replace(/^export /, '')).join('\n')))

function fixture({ reports = true, stored = {}, firstRunPending = false } = {}) {
  const sent = [], dialogs = [], notices = []
  const node = () => ({ setAttribute() {}, remove() {}, textContent: '', value: '' })
  const s = {
    boot: { reports }, firstRunPending, config: {}, notice: undefined, sent, dialogs, notices, stored,
    localStorage: { getItem: key => stored[key] ?? null, setItem: (key, value) => { stored[key] = value } },
    t: (key, ...args) => key.replace(/\{(\d+)\}/g, (_, i) => String(args[i])), tx: String,
    setNotice: text => notices.push(text), window: { setTimeout() {} },
    invoke: async (command, args) => { sent.push([command, args]); if (s.fail) throw s.fail; return 'K7QX2M' },
    buildDiagnostics: async () => 'Vodkarus diagnostics\nGPU: RTX',
    document: {
      getElementById: () => null, body: { append() {} },
      querySelector: () => dialogs.find(d => d.open) ?? null,
      createElement(tag) {
        const parts = {}
        const listeners = []
        const made = {
          ...node(), open: false, returnValue: '',
          querySelector: name => parts[name] ??= { ...node(), addEventListener() {} },
          addEventListener: (_, run) => listeners.push(run),
          showModal() { made.open = true },
          close(value = '') { made.open = false; made.returnValue = value; listeners.splice(0).forEach(run => run()) },
        }
        if (tag === 'dialog') dialogs.push(made)
        return made
      },
    },
  }
  script.runInNewContext(s)
  return s
}
const crash = { active: false, kind: 'play', crash: { id: 'unknown', exitCode: 0xC0000409 } }
const ended = { ...crash, crash: { id: 'unknown', exitCode: 1 } }

test('Nothing is sent before a yes, and closing the question is a no', async () => {
  const s = fixture()
  await s.reportCrash(crash)
  assert.deepEqual(s.sent, [])
  s.askForReports()
  assert.equal(s.dialogs.length, 1)
  assert.match(s.dialogs[0].innerHTML, /value="no" autofocus/)
  s.dialogs[0].close()
  assert.equal(s.crashReports(), false)
  await s.reportCrash(crash)
  assert.deepEqual(s.sent, [])
  s.askForReports()
  assert.equal(s.dialogs.length, 1, 'asked only once')
})

test('The question waits for the first setup, for another dialog and for a build that can send', () => {
  const setup = fixture({ firstRunPending: true })
  setup.askForReports()
  const plain = fixture({ reports: false })
  plain.askForReports()
  const busy = fixture()
  busy.dialogs.push({ open: true })
  busy.askForReports()
  assert.deepEqual([setup.dialogs.length, plain.dialogs.length, busy.dialogs.length], [0, 0, 1])
  assert.equal(busy.crashReports(), undefined)
})

test('After a yes only game crashes are sent, at most three until the launcher closes', async () => {
  const s = fixture()
  s.askForReports()
  s.dialogs[0].close('yes')
  assert.equal(s.stored['vodka.crashReports'], '1')
  for (const other of [ended, { ...crash, crash: null }, { ...crash, kind: 'shaders' }, { ...crash, active: true }]) await s.reportCrash(other)
  assert.deepEqual(s.sent, [])
  for (let i = 0; i < 5; i++) await s.reportCrash(crash)
  assert.equal(s.sent.length, 3)
  assert.deepEqual({ ...s.sent[0][1] }, { kind: 'crash', note: '', report: 'Vodkarus diagnostics\nGPU: RTX' })
})

test('A report by hand sends the text it shows and stays open when it fails', async () => {
  const s = fixture({ stored: { 'vodka.crashReports': '0' } })
  await s.openReport()
  const dialog = s.dialogs[0]
  dialog.querySelector('textarea').value = 'It froze'
  s.fail = 'report-busy'
  const button = dialog.querySelector('#report-send')
  await button.onclick()
  assert.equal(dialog.open, true)
  assert.equal(button.disabled, false)
  assert.match(dialog.querySelector('.report-error').textContent, /^Too many reports/)
  s.fail = undefined
  await button.onclick()
  assert.equal(dialog.open, false)
  assert.deepEqual({ ...s.sent[1][1] }, { kind: 'manual', note: 'It froze', report: dialog.querySelector('pre').textContent })
  assert.equal(s.crashReports(), false, 'the earlier answer stays')
})

const env = { FLUXER_WEBHOOK: 'https://channel.example/webhooks/1/secret' }
const REPORT = 'Vodkarus diagnostics\nLauncher 1.1.0 (build dev)\nGPU: NVIDIA GeForce RTX 4060 @everyone\nProcessor: 13th Gen Intel(R) Core(TM) i7-13620H\nLogical cores: 16\nLast Play failure (current session, attempt #1): {"id":"gpu-removed","exitCode":1}\n'
const ask = (body, headers = {}, method = 'POST') => new Request('https://relay.example/', {
  method, headers: { 'cf-connecting-ip': '192.0.2.' + Math.random(), ...headers },
  ...(method === 'POST' ? { body: typeof body === 'string' ? body : JSON.stringify(body) } : {}),
})
async function relayed(t, body, headers, status = 204) {
  const calls = []
  t.mock.method(globalThis, 'fetch', async (url, init) => { calls.push([String(url), init]); return new Response(null, { status }) })
  const reply = await relay.fetch(ask(body, headers), env)
  return { reply, calls, json: await reply.json() }
}

test('The relay passes a report on without pings, addresses or its secret', async t => {
  const { reply, calls, json } = await relayed(t, { kind: 'crash', version: '1.1.0', note: 'see <@1> @everyone', report: REPORT }, { 'cf-connecting-ip': '192.0.2.77' })
  assert.equal(reply.status, 200)
  assert.match(json.id, /^[2-9A-HJKMNP-Z]{8}$/)
  assert.equal(calls[0][0], env.FLUXER_WEBHOOK)
  assert.equal(calls[0][1].redirect, 'manual', 'Cloudflare refuses every other value but follow')
  const form = calls[0][1].body
  const message = JSON.parse(form.get('payload_json'))
  assert.deepEqual(message.allowed_mentions, { parse: [] })
  assert.match(message.content, /Card: NVIDIA GeForce RTX 4060 everyone\nProcessor: 13th Gen Intel\(R\) Core\(TM\) i7-13620H\nCrash: gpu-removed\nPlayer: see 1 everyone/)
  assert.equal(await form.get('files[0]').text(), REPORT)
  assert.doesNotMatch(form.get('payload_json') + JSON.stringify(json), /192\.0\.2|secret/)
})

test('The relay refuses other requests before it calls the channel', async t => {
  const good = { kind: 'crash', version: '1.1.0', report: REPORT }
  for (const [body, headers, status] of [
    ['no json', {}, 400], [{ ...good, kind: 'spam' }, {}, 400], [{ ...good, report: 'buy now' }, {}, 400],
    [{ ...good, version: '1.1.0\n@everyone' }, {}, 400], [good, { origin: 'https://page.example' }, 403],
    [{ ...good, report: REPORT + 'x'.repeat(90_000) }, {}, 413],
  ]) {
    const { reply, calls } = await relayed(t, body, headers)
    assert.equal(reply.status, status)
    assert.equal(calls.length, 0)
    t.mock.restoreAll()
  }
  assert.equal((await relay.fetch(ask('', {}, 'GET'), env)).status, 405)
})

test('The relay limits one sender and reports a full channel as busy', async t => {
  const good = { kind: 'manual', version: '1.1.0-beta.2', report: REPORT }
  const seen = []
  for (let i = 0; i < 7; i++) {
    seen.push((await relayed(t, good, { 'cf-connecting-ip': '198.51.100.9' })).reply.status)
    t.mock.restoreAll()
  }
  assert.deepEqual(seen, [200, 200, 200, 200, 200, 200, 429])
  assert.equal((await relayed(t, good, {}, 429)).reply.status, 429)
  t.mock.restoreAll()
  assert.equal((await relayed(t, good, {}, 500)).reply.status, 502)
})
