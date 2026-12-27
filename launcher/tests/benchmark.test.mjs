import assert from 'node:assert/strict'
import test from 'node:test'
import { runInNewContext } from 'node:vm'
import ts from 'typescript'
import { resolutionChoices, resolutionGroups } from '../src/controls.ts'
import { launcherScript, modules } from './launcher-source.mjs'

function load(file, bindings, result) {
  const source = modules.find(module => module.fileName === file).statements
    .filter(node => !ts.isImportDeclaration(node))
    .map(node => node.getText().replace(/^export /, '')).join('\n')
  return runInNewContext(launcherScript(source + '\n;' + result), bindings)
}

function fixture(overrides = {}) {
  const calls = []
  const idle = { active: false, cacheReady: false, downloading: false, virageInstalled: false, virageVersion: '0.7.3', runs: [] }
  const options = modules.find(module => module.fileName === 'render.ts').statements
    .find(node => ts.isFunctionDeclaration(node) && node.name?.text === 'resolutionOptions')
  const resolutionOptions = runInNewContext(launcherScript(options.getText() + '\n;resolutionOptions'), {
    definitions: new Map(), resolutionChoices, resolutionGroups, esc: String, formatChoiceLabel: String, ...overrides,
  })
  const api = load('pages/benchmark.ts', {
    resolutionOptions,
    esc: String, t: String, tx: String, formatChoiceLabel: String, getLanguage: () => 'en',
    isBusyProcess: () => false, shadersReady: () => true, icons: {}, virageIcon: '',
    config: { paths: { gameDir: 'game', larpExe: 'core', dataDir: 'data', cacheDir: 'cache' }, launch: { console: 'series-x' } },
    values: {}, confirmAction: async () => true,
    openBenchmarkRun: async id => calls.push(['open', id]),
    deleteBenchmarkRun: async id => calls.push(['delete', id]),
    benchmarkHistory: async () => idle, updateChrome() {}, definitions: new Map(),
    flushPendingWrites: async () => calls.push('flush'), startBenchmark: async () => calls.push('start'),
    ...overrides,
  }, '({ page, renderBenchmark, renderDetail, manageRun, refresh, start })')
  api.page.history = { ...idle }
  return { ...api, calls }
}

test('Benchmark variants show all output groups and keep the selected size', () => {
  const { page, renderBenchmark } = fixture({ hardware: { displayWidth: 5120, displayHeight: 1440 } })
  page.variants.push({ resolution: '2160x1440', profile: 'current', upscaler: 'current', upscalerMode: 'current', textureDetail: 'current' })
  const select = renderBenchmark().match(/data-bench-field="resolution"[^>]*>([\s\S]*?)<\/select>/)[1]
  assert.equal(select.match(/<optgroup/g).length, 6)
  assert.equal(select.match(/<option /g).length, 25)
  assert.match(select, /value="current">Current<\/option><optgroup label="32:9">/)
  assert.match(select, /value="2160x1440" selected/)
})

test('Benchmark explains the initial download and distinguishes it from running and stopping', () => {
  const { page, renderBenchmark } = fixture()
  assert.match(renderBenchmark(), /First run downloads VIrage/)
  Object.assign(page.history, { active: true, downloading: true })
  assert.match(renderBenchmark(), /Downloading VIrage…/)
  assert.doesNotMatch(renderBenchmark(), /First run downloads/)
  Object.assign(page.history, { downloading: false, virageInstalled: true })
  assert.match(renderBenchmark(), /Running…/)
  page.stopping = true
  assert.match(renderBenchmark(), /Stopping…/)
})

test('A populated cache unlocks a restarted launcher and profile changes only add a hint', async () => {
  const { page, renderBenchmark, refresh } = fixture({
    shadersReady: () => false,
    benchmarkHistory: async cacheDir => ({ active: false, cacheReady: cacheDir === 'cache', runs: [] }),
  })
  assert.match(renderBenchmark(), /data-bench-start disabled/)
  await refresh()
  assert.doesNotMatch(renderBenchmark(), /data-bench-start disabled/)
  assert.match(renderBenchmark(), /Frame generation is always off/)
  const variant = { profile: 'series-x', resolution: 'current', upscaler: 'current', upscalerMode: 'current', textureDetail: 'current' }
  page.variants.push(variant)
  assert.doesNotMatch(renderBenchmark(), /different console profile/)
  variant.profile = 'series-s'
  assert.match(renderBenchmark(), /different console profile/)
  assert.doesNotMatch(renderBenchmark(), /data-bench-start disabled/)
  const baselineOnly = fixture({ shadersReady: profile => profile !== 'series-s' })
  baselineOnly.page.variants.push(variant)
  assert.match(baselineOnly.renderBenchmark(), /different console profile/)
  const fresh = fixture()
  fresh.page.variants.push(variant)
  assert.doesNotMatch(fresh.renderBenchmark(), /different console profile/)
})

test('Start waits for pending settings and aborts on write failure or Stop', async () => {
  const ready = fixture()
  await ready.start()
  assert.deepEqual(ready.calls, ['flush', 'start'])
  const failed = fixture({ flushPendingWrites: async () => { throw Error('write failed') } })
  await failed.start()
  assert.match(failed.page.error, /write failed/)
  assert.equal(failed.page.pending, false)
  assert.deepEqual(failed.calls, [])
  const stopped = fixture({ flushPendingWrites: async () => { stopped.page.stopping = true } })
  await stopped.start()
  assert.deepEqual(stopped.calls, [])
})

test('Details show pacing, open the selected folder and drop deleted runs from comparisons', async () => {
  const { page, renderDetail, manageRun, calls } = fixture()
  const run = { id: 'run-1', started: 1, passes: [], track: 'atlantic', variant: 0, settings: { vsync: 'on', frame_pacing: 'off' } }
  page.history.runs = [run]
  page.detail = run.id
  page.selected = [run.id, 'run-2']
  assert.match(renderDetail(run), /VSync<\/dt><dd>on/)
  assert.match(renderDetail(run), /Smooth frame pacing<\/dt><dd>off/)
  page.history.active = true
  assert.match(renderDetail(run), /data-bench-delete="run-1" disabled/)
  await manageRun(run.id, false)
  await manageRun(run.id, true)
  assert.deepEqual(calls, [['open', 'run-1']])
  page.history.active = false
  await manageRun(run.id, true)
  assert.deepEqual(calls.at(-1), ['delete', 'run-1'])
  assert.equal(page.detail, '')
  assert.deepEqual([...page.selected], ['run-2'])
  assert.equal(page.history.runs.length, 0)
})

test('PNG report uses its translated heading and finite chart coordinates for invalid frame times', async () => {
  const labels = []
  const ctx = new Proxy({
    fillText: label => labels.push(label),
    roundRect: (...args) => assert.ok(args.slice(0, 4).every(Number.isFinite)),
    measureText: () => ({ width: 10 }),
  }, { get: (target, key) => target[key] ?? (() => {}) })
  const canvas = { getContext: () => ctx, toBlob: done => done({}) }
  const { renderReport, fpsAt } = load('pages/benchmark/report.ts', {
    Image: class { async decode() {} }, virageIcon: '',
    Path2D: class { addPath() {} }, document: { createElement: () => canvas },
    getComputedStyle: () => ({ getPropertyValue: () => '' }),
  }, '({ renderReport, fpsAt })')
  for (const ms of [0, -1, Infinity, NaN, Number.MIN_VALUE]) assert.equal(fpsAt(ms), 0)
  assert.equal(fpsAt(20), 50)
  await renderReport([{ summary: { fps_mean: 60, frametime_p95_ms: 0, frametime_p99_ms: -1 } }], {
    title: 'Rapport', credit: 'Avec VIrage', track: 'Atlantic', name: () => 'A', number: String, vram: () => 'VRAM  5.8 GB', settings: () => [],
    metrics: ['FPS', 'p95', 'p99'],
  })
  assert.ok(labels.includes('Rapport · Atlantic'))
  assert.ok(labels.includes('VRAM  5.8 GB'))
  assert.ok(labels.some(label => label.startsWith('Avec VIrage')))
})

test('Runs show their peak video memory, and older ones without a record a dash', () => {
  const { page, renderBenchmark, renderDetail } = fixture()
  const run = (id, vram) => ({
    id, vram, batch: 'b', variant: 0, repeat: 1, warmup: false, started: 1, track: 'atlantic', trackHash: 't', status: 'complete',
    passes: [], settings: {}, summary: { fps_mean: 60, frametime_p95_ms: 20, frametime_p99_ms: 25 },
  })
  page.history.runs = [run('a', { peakMb: 5939, medianMb: 5363, budgetMb: 7168 }), run('b', null)]
  assert.match(renderBenchmark(), /Peak VRAM<\/th>/)
  assert.match(renderBenchmark(), /<td>5\.8 GB<\/td>/)
  assert.match(renderDetail(page.history.runs[0]), /Peak VRAM<\/dt><dd>5\.8 GB \/ 7\.0 GB/)
  assert.doesNotMatch(renderDetail(page.history.runs[1]), /Peak VRAM/)
  page.history.runs = [run('b', null)]
  assert.doesNotMatch(renderBenchmark(), / GB<\/td>/)
})

test('Missing load counters explain how to rebuild them, other failures do not', () => {
  const { page, renderBenchmark, renderDetail } = fixture({ backendText: String })
  const run = message => ({ id: 'a', passes: [], settings: {}, duration: 60, message })
  for (const reason of ['stopped responding', 'unavailable; see load.stderr.log']) {
    const html = renderDetail(run(`Windows load counters ${reason} (VIrage failed (exit code: 19))`))
    assert.match(html, /rebuild the Windows performance counters/)
    assert.match(html, /C:\\Windows\\System32\\lodctr\.exe \/R\nC:\\Windows\\SysWOW64\\lodctr\.exe \/R\nwinmgmt \/resyncperf/)
  }
  assert.doesNotMatch(renderDetail(run('VIrage failed (exit code: 13)')), /lodctr/)
  page.error = 'Error: Windows load counters stopped responding'
  assert.match(renderBenchmark(), /role="alert"[\s\S]*lodctr/)
})

test('A PC too busy for the benchmark names the programs', () => {
  const { page, renderBenchmark, renderDetail } = fixture({
    backendText: String,
    tx: (source, ...args) => args.reduce((text, arg, i) => text.replace(`{${i}}`, arg), source).replaceAll('<', '&lt;').replaceAll('>', '&gt;'),
  })
  const message = 'Background CPU/GPU load stayed above limits; see load.jsonl (VIrage failed (exit code: 16))'
  const run = { id: 'a', passes: [], settings: {}, duration: 60, message, busy: [{ name: '<chrome>', percent: 12 }, { name: 'obs64', percent: 6 }] }
  assert.match(renderDetail(run), /below 15% of the processor[\s\S]*&lt;chrome&gt; \(12%\), obs64 \(6%\)/)
  assert.doesNotMatch(renderDetail({ ...run, busy: [] }), /Busiest programs/)
  assert.doesNotMatch(renderDetail({ ...run, message: 'VIrage failed (exit code: 13)' }), /Busiest|below 15%/)
  page.error = message
  assert.match(renderBenchmark(), /role="alert"[\s\S]*below 15% of the processor/)
})

test('A closed game window is told apart from a crash during the flight', () => {
  const { renderDetail } = fixture({ backendText: String })
  const detail = code => renderDetail({ id: 'a', passes: [], settings: {}, duration: 60, message: `Victory exited during flyover (${code}) (VIrage failed (exit code: 13))` })
  assert.match(detail(0), /The game window was closed/)
  assert.doesNotMatch(detail(3221225477), /The game window was closed/)
})
