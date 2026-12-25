import assert from 'node:assert/strict'
import { posix } from 'node:path'
import test from 'node:test'
import { runInNewContext } from 'node:vm'
import ts from 'typescript'
import { launcherScript, modules, statements } from './launcher-source.mjs'

test('launcher modules have no import cycles and pages never import the shell', () => {
  const graph = new Map()
  for (const file of modules) {
    const imports = file.statements.filter(ts.isImportDeclaration)
      .map(node => node.moduleSpecifier.text)
      .filter(path => path.startsWith('.') && !path.endsWith('.css'))
      .map(path => posix.join(posix.dirname(file.fileName), path.replace(/\.ts$/, '') + '.ts'))
    graph.set(file.fileName, imports)
    if (file.fileName.startsWith('pages/')) {
      assert.ok(!imports.includes('shell.ts') && !imports.includes('main.ts'), file.fileName)
    }
  }
  const visited = new Set()
  function visit(name, stack) {
    if (visited.has(name)) return
    assert.ok(!stack.includes(name), [...stack, name].join(' -> '))
    for (const dependency of graph.get(name) ?? []) visit(dependency, [...stack, name])
    visited.add(name)
  }
  for (const name of graph.keys()) visit(name, [])
})

const names = ['gameFileWarning', 'getTopbarSubtitle', 'primaryTab', 'drawnTab', 'sectionTabs', 'selectSub', 'selectTab', 'goTo', 'openPage', 'normalizeTab', 'playShown', 'placePlay', 'navigate', 'runAction', 'renderPane', 'applySetupFix', 'selectSettingsSection', 'resetActiveSettingsTab', 'updateSystemBadge']
const handlers = statements.filter(node => ts.isFunctionDeclaration(node) && names.includes(node.name.text))
assert.equal(handlers.length, names.length)
const registry = statements.find(node => ts.isVariableStatement(node) &&
  node.declarationList.declarations[0].name.getText() === 'pages')
const tabs = statements.filter(node => ts.isVariableStatement(node) &&
  ['primary', 'subTabs'].includes(node.declarationList.declarations[0].name.getText()))
const script = launcherScript([registry, ...tabs, ...handlers].map(node => node.getText().replace(/^export /, '')).join('\n') + '\nObject.keys(pages)')

function fixture() {
  const calls = []
  const canvas = { dataset: {} }
  const system = { classList: { toggle: (_, active) => { system.logs = active } } }
  const frame = { dataset: {} }
  const panes = Object.fromEntries(['Play', 'Settings', 'Saves', 'Mods', 'System'].map(name => ['pane-' + name, { style: {} }]))
  const page = label => ({ render: () => label })
  const state = {
    closeDropdown() {}, syncDropdowns() {}, dropdownTarget: field => field,
    esc: String, tx: String, document: { querySelector: () => ({ focus: () => calls.push('focus row') }) },
    boot: { platform: { actions: ['benchmark'] } },
    tab: 'Play', subTab: 'Health', icons: {}, canvas, system, panes, frame, calls,
    showPage: (name, smooth) => { state.shown = name + (smooth ? ' smoothly' : '') }, backToTop: () => calls.push('top'), positionProfileBar() {}, fixedPages: () => !!state.fixed, playPageOn: () => !state.noPlay, playEntry: { hidden: false }, playSheet: { hidden: false }, keepNews: () => false, noteNews() {}, positionMarks: () => calls.push('marks'),
    playPage: page('play'), settingsPage: page('settings'), benchmarkPage: page('benchmark'), savesPage: page('saves'),
    modsPage: page('mods'), systemPage: page('system'), logsPage: page('logs'),
    pathStates: { dataDir: { state: 'ok' } },
    el(id) {
      if (id === 'canvas') return canvas
      if (panes[id]) return panes[id]
      if (id === 'page-System') return system
      if (id === 'page-Play') return state.playSheet
      if (id === 'tab-Play') return state.playEntry
      if (id === 'app-frame') return frame
      return { dataset: {}, querySelector() {}, querySelectorAll: () => [], focus: () => calls.push('focus ' + id), scrollIntoView: () => calls.push('scroll ' + id) }
    },
    updateChrome() {}, fadePage: () => calls.push('fade'), drawSettingsTabContent() {},
    renderProfileControls: () => 'PROFILE BAR',
    refreshPcChecks: async () => calls.push('checks'),
    selectedRuntimes: () => ({ pending: [] }), setupChecks: [], t: (text, ...args) => text.replace(/\{(\d+)\}/g, (_, i) => args[i]),
    refreshSettings() {}, refreshDisplays: () => calls.push('displays'),
    refreshRuntimes: () => calls.push('runtimes'),
    refreshSaveSources: () => calls.push('saves'), refreshMods: () => calls.push('mods'),
  }
  const ids = runInNewContext(script, state)
  assert.deepEqual([...runInNewContext('primary', state)], ['Play', 'Settings', 'Saves', 'Mods', 'System'])
  const original = state.el
  state.badge = {}
  state.tabSystem = { ...original('tab-System'), setAttribute(k, v) { this[k] = v }, removeAttribute(k) { delete this[k] } }
  state.el = id => id === 'nav-badge-system' ? state.badge : id === 'tab-System' ? state.tabSystem : original(id)
  assert.deepEqual([...ids], ['Play', 'Settings', 'Benchmark', 'Saves', 'Mods', 'System', 'Logs'])
  for (const id of ids) assert.equal(state.normalizeTab(id), id)
  return state
}

test('Benchmark is a Windows-only section of System and falls back to Health', () => {
  const s = fixture()
  s.selectTab('System')
  const sections = () => [...s.sectionTabs().matchAll(/data-sub="([^"]+)"/g)].map(match => match[1])
  assert.deepEqual(sections(), ['Health', 'Runtimes', 'Benchmark', 'Logs'])
  s.selectSub('Benchmark')
  assert.equal(s.tab, 'Benchmark')
  assert.equal(s.subTab, 'Benchmark')
  assert.equal(s.panes['pane-System'].innerHTML, 'benchmark')
  assert.equal(s.shown, 'System')
  s.selectSub('Logs')
  assert.equal(s.tab, 'Logs')
  s.boot.platform.actions = []
  assert.deepEqual(sections(), ['Health', 'Runtimes', 'Logs'])
  s.selectSub('Runtimes')
  s.selectTab('Benchmark')
  assert.equal(s.tab, 'System')
  assert.equal(s.subTab, 'Health')
  assert.equal(s.panes['pane-System'].innerHTML, 'system')
})

test('legacy links focus the menu and show the right System section', () => {
  const s = fixture()
  s.selectTab('Runtimes', true)
  assert.equal(s.panes['pane-System'].innerHTML, 'system')
  assert.equal(s.canvas.dataset.sub, 'Runtimes')
  assert.deepEqual(s.calls.splice(0), ['fade', 'checks', 'runtimes', 'focus tab-System'])
  s.selectTab('Setup', true)
  assert.equal(s.shown, 'System')
  assert.equal(s.canvas.dataset.sub, 'Health')
  assert.deepEqual(s.calls.splice(0), ['fade', 'checks', 'runtimes', 'focus tab-System'])
  s.selectTab('Console', true)
  assert.equal(s.panes['pane-System'].innerHTML, 'logs')
  assert.equal(s.system.logs, true)
  assert.deepEqual(s.calls, ['fade', 'focus tab-System'])
})

test('all pages are drawn together, and first-run setup hides the view on Play', () => {
  for (const firstRunPending of [false, true]) {
    const s = Object.assign(fixture(), { firstRunPending })
    s.renderPane()
    assert.deepEqual(Object.values(s.panes).map(pane => pane.innerHTML), ['play', 'settings', 'saves', 'mods', 'system'])
    assert.equal(s.frame.dataset.home, String(!firstRunPending))
    for (const pane of Object.values(s.panes)) pane.innerHTML = ''
    s.renderPane('Saves', 'Logs')
    assert.deepEqual(Object.values(s.panes).map(pane => pane.innerHTML), ['', '', 'saves', '', ''], 'only a page that is shown')
  }
})

test('a player can hide Play, but first-run setup brings it back', () => {
  const s = fixture()
  s.noPlay = true
  s.renderPane('Play')
  assert.deepEqual([s.playSheet.hidden, s.playEntry.hidden, s.tab, s.shown], [true, true, 'Settings', 'Settings'])
  s.selectTab('Play')
  assert.equal(s.tab, 'Settings')
  const press = key => s.navigate({ key, ctrlKey: true, preventDefault() {} })
  press('2')
  assert.equal(s.tab, 'Saves', 'the shortcuts follow the menu')
  press('5')
  assert.equal(s.tab, 'Saves')
  s.firstRunPending = true
  s.renderPane('Play')
  assert.deepEqual([s.playSheet.hidden, s.playEntry.hidden], [false, false])
  s.selectTab('Play')
  assert.equal(s.tab, 'Play')
  s.firstRunPending = false
  s.renderPane('Play')
  assert.deepEqual([s.playSheet.hidden, s.tab], [true, 'Settings'], 'hidden again after setup')
})

test('the main menu scrolls to a page, keeps the section of System and reads what may have changed', () => {
  const s = Object.assign(fixture(), { tab: 'Mods' })
  s.openPage('Play')
  assert.deepEqual([s.tab, s.shown], ['Play', 'Play smoothly'])
  assert.deepEqual(s.calls.splice(0), ['displays'])
  s.selectTab('Logs')
  assert.equal(s.shown, 'System')
  s.openPage('Saves')
  assert.deepEqual([s.tab, s.subTab, s.shown], ['Saves', 'Logs', 'Saves smoothly'])
  s.openPage('System')
  assert.deepEqual([s.tab, s.subTab, s.shown], ['Logs', 'Logs', 'System smoothly'])
  s.selectTab('Play')
  s.selectTab('System')
  assert.deepEqual([s.tab, s.subTab], ['System', 'Health'], 'links go to the overview')
})

test('with fixed pages, a new page places its tab mark and fades in', () => {
  const s = Object.assign(fixture(), { fixed: true })
  s.openPage('Saves')
  assert.deepEqual(s.calls.splice(0), ['saves', 'marks', 'fade'])
  s.openPage('Saves')
  assert.deepEqual(s.calls, [])
})

test('same-page and cross-page section selection show the panel named by Reset', async () => {
  for (const tab of ['Play', 'Settings']) {
    const s = fixture()
    s.tab = tab
    s.search = 'resolution'
    s.changedOnly = true
    s.settingsTab = 'graphics'
    s.definitions = new Map()
    s.settingsSections = () => [{ id: 'game', label: 'Game' }, { id: 'graphics', label: 'Display' }]
    s.drawSettingsTabContent = () => { s.panel = s.settingsSections().find(item => item.id === s.settingsTab).label }
    s.confirmSection = label => { s.prompt = label; return false }
    s.selectSettingsSection('game', s.selectTab)
    await s.resetActiveSettingsTab({})
    assert.equal(s.search, '')
    assert.equal(s.changedOnly, false)
    assert.ok(tab === 'Settings' ? s.calls.includes('top') : s.shown === 'Settings')
    assert.equal(s.panel, 'Game')
    assert.equal(s.prompt, s.panel)
    assert.equal(s.calls.at(-1), 'focus row')
  }
})

test('System combines checks and runtime counts, and installation opens its own progress even after failure', async () => {
  const s = fixture()
  s.runtimesChecked = true
  s.selectedRuntimes = () => ({ pending: [{}, {}] })
  s.setupChecks = [{ status: 'bad' }, { status: 'ok' }]
  s.updateSystemBadge()
  assert.equal(s.badge.textContent, '3')
  assert.match(s.tabSystem['aria-description'], /PC checks needing attention · 1 · Runtimes pending · 2/)
  s.runtimeBusy = true
  s.runtimeProgress = { id: 'fsr' }
  s.process = { active: false, failed: true }
  const original = s.el
  s.el = id => id === 'progress-fsr' ? { closest: () => original('row-fsr') } : original(id)
  await s.runAction('rail-status')
  assert.equal(s.tab, 'System')
  assert.ok(s.calls.includes('scroll row-fsr'))
  assert.ok(!s.calls.includes('runtimes'))
})

test('import shortcut opens Saves without running PC or runtime checks', async () => {
  const s = fixture()
  s.tab = 'Settings'
  await s.runAction('show-saves')
  assert.equal(s.shown, 'Saves')
  assert.deepEqual(s.calls, ['saves', 'focus saves-heading'])
})

test('finishing a PC fix unlocks imports on Saves', async () => {
  const s = fixture()
  const fix = Promise.withResolvers()
  s.setupResults = {}
  s.invoke = () => fix.promise
  s.selectTab('System')
  const done = s.applySetupFix('pagefile')
  s.selectTab('Saves')
  assert.equal(s.setupBusy, 'pagefile')
  s.panes['pane-Saves'].innerHTML = 'locked'
  fix.resolve('done')
  assert.equal(await done, true)
  assert.equal(s.setupBusy, null)
  assert.equal(s.panes['pane-Saves'].innerHTML, 'saves')
})

test('Manage profiles opens Settings and focuses the selector', async () => {
  const s = fixture()
  const bar = { showPopover() { this.open = true } }
  const el = s.el
  s.el = id => id === 'settings-profile-bar' ? bar : el(id)
  await s.runAction('manage-profiles')
  assert.equal(s.tab, 'Settings')
  assert.equal(bar.open, true)
  assert.deepEqual(s.calls, ['displays', 'focus settings-profile'])
})

test('the idle game file warning opens System Health even from a different System subtab', async () => {
  const s = fixture()
  s.tab = 'System'
  s.subTab = 'Runtimes'
  s.setupChecks = [{ id: 'gamefiles', status: 'bad' }]
  await s.runAction('rail-status')
  assert.equal(s.tab, 'System')
  assert.equal(s.subTab, 'Health')
  assert.ok(s.calls.includes('checks'))
})
