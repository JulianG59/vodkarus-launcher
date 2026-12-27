import assert from 'node:assert/strict'
import test from 'node:test'
import ts from 'typescript'
import { runInNewContext } from 'node:vm'
import { launcherScript, modules } from './launcher-source.mjs'

const file = modules.find(module => module.fileName === 'pages/quit-game.ts')
const source = file.statements.filter(node => !ts.isImportDeclaration(node)).map(node => node.getText().replace(/^export /, '')).join('\n')

function fixture(quitGame) {
  const calls = []
  const s = {
    calls, mods: { quitGame }, config: { language: 'en' }, settingsTab: 'game', search: '', changedOnly: false, modsBusy: false,
    t: (text, ...args) => text.replace(/\{(\d)\}/g, (_, at) => args[at]), renderSwitch: (_kind, _key, _label, checked, disabled) => `${checked ? 'on' : 'off'}${disabled ? ' locked' : ''}`,
    document: { body: 1, activeElement: 1 }, el: () => ({ focus: () => { s.focused = true } }),
    profileEditBlocked: () => s.modsBusy || !!s.playing, renderPane: page => calls.push('draw ' + page),
    drawSettingsTabContent: () => calls.push('row ' + s.row()), syncSettingsCounts: () => calls.push('counts'),
    confirmAction: async (_heading, body) => { s.asked = body; return s.answer ?? true },
    flashSaved: () => calls.push('saved'), setNotice: text => calls.push(String(text)),
    invoke: async (command, { enabled }) => { calls.push(`${command} ${enabled}`); if (s.fails) throw s.fails; s.next = { ...quitGame, installed: true, enabled } },
    refreshMods: async () => { s.mods = { quitGame: s.next ?? s.mods.quitGame } },
    row: () => s.renderQuitGameRow().match(/(on|off)( locked)?\s*<\/div>/)?.[0].replace(/\s*<\/div>/, ''),
  }
  s.tx = s.t
  runInNewContext(launcherScript(source), s)
  return s
}
const none = { installed: false, enabled: false, ownVise: false }

test('Quit Game is off by default and downloads nothing without a clear yes', async () => {
  const s = fixture(none)
  assert.equal(s.row(), 'off')
  s.answer = false
  await s.setQuitGame(true)
  assert.match(s.asked, /VISE 0\.9\.10 by letilav0[^]*NativeQuit 0\.4\.4 by 0xAuro[^]*without asking again/)
  assert.deepEqual(s.calls, ['row off'], 'the switch goes back')
  s.answer = true
  await s.setQuitGame(true)
  assert.deepEqual(s.calls.slice(1), ['draw Mods', 'row on locked', 'set_quit_game true', 'saved', 'row on'])
  assert.equal(s.modsBusy, false)
  assert.ok(s.focused)
})

test('turning it off, and on again, needs no question', async () => {
  const s = fixture({ installed: true, enabled: true, ownVise: false })
  await s.setQuitGame(false)
  await s.setQuitGame(true)
  assert.equal(s.asked, undefined)
  assert.deepEqual(s.calls.filter(call => call.startsWith('set_')), ['set_quit_game false', 'set_quit_game true'])
})

test('the installed versions are named, but not the one of a player\'s own VISE', () => {
  assert.doesNotMatch(fixture(none).renderQuitGameRow(), /NativeQuit/)
  assert.match(fixture({ installed: true, enabled: false, ownVise: false }).renderQuitGameRow(), /VISE 0\.9\.10, NativeQuit 0\.4\.4/)
  const own = fixture({ installed: true, enabled: true, ownVise: true }).renderQuitGameRow()
  assert.match(own, /NativeQuit 0\.4\.4/)
  assert.doesNotMatch(own, /VISE \d/)
})

test('a failed download turns the switch back and says why', async () => {
  const s = fixture(none)
  s.fails = 'Downloading VISE: offline'
  await s.setQuitGame(true)
  assert.ok(s.calls.includes('Downloading VISE: offline'))
  assert.equal(s.calls.at(-1), 'row off')
})

test("a player's own VISE is not downloaded again, and its effect on frame generation is named", async () => {
  const s = fixture({ ...none, ownVise: true })
  s.answer = false
  await s.setQuitGame(true)
  assert.doesNotMatch(s.asked, /letilav0/)
  assert.match(s.asked, /frame_gen_compat/)
})

test('it waits for the game to end, and is missing where it is not supported', async () => {
  const s = fixture(none)
  s.playing = true
  await s.setQuitGame(true)
  assert.deepEqual(s.calls, ['Stop the current operation before changing mods.', 'row off'])
  s.mods.quitGame = null
  assert.equal(s.renderQuitGameRow(), '')
})
