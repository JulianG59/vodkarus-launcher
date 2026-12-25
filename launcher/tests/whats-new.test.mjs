import assert from 'node:assert/strict'
import { registerHooks } from 'node:module'
import test from 'node:test'
import { launchFields } from '../src/controls.ts'

const state = globalThis.newsState = { tab: 'Settings', config: {} }
registerHooks({
  resolve(specifier, context, next) {
    if (specifier === './state') return { url: 'data:text/javascript,export const state = globalThis.newsState', shortCircuit: true }
    return next(specifier.startsWith('.') && !specifier.endsWith('.ts') ? specifier + '.ts' : specifier, context)
  },
})
const { hasNews, keepNews, newer, news, newsSearch, newsTag, noteNews, setKeepNews, startNews } = await import('../src/whats-new.ts')
const { settingsSections } = await import('../src/pages/settings/sections.ts')

/** `draw` lists the options with a tag in the open section. */
function player(stored = {}) {
  let drawn = []
  globalThis.localStorage = { getItem: key => stored[key] ?? null, setItem: (key, value) => { stored[key] = value } }
  globalThis.document = { querySelectorAll: () => drawn.filter(newsTag).map(key => ({ dataset: { news: key } })) }
  state.tab = 'Settings'
  state.config = {}
  return { stored, draw(...keys) { drawn = keys; noteNews() }, start: (version = '1.0.2', firstRun = false) => startNews(version, firstRun) }
}

test('versions compare by number', () => {
  assert.deepEqual([newer('1.0.10', '1.0.9'), newer('1.0.2', '1.0.2'), newer('1.0.2', ''), newer('1.0.2', '1.1.0')], [true, false, true, false])
})

test('an update shows its tags until the launcher closes', () => {
  const p = player()
  p.start()
  p.draw('quitGame')
  assert.equal(newsTag('quitGame'), 'New')
  p.start()
  assert.equal(newsTag('quitGame'), undefined)
  assert.equal(newsTag('longPage'), 'New', 'a section that was not opened keeps its tags')
  assert.equal(newsTag('rt_local_shadows'), 'Updated')
  assert.equal(newsTag('language'), undefined)
})

test('tags drawn below another page do not count as seen', () => {
  const p = player()
  p.start()
  state.tab = 'Play'
  p.draw('quitGame')
  p.start()
  assert.equal(newsTag('quitGame'), 'New')
})

test('the switch keeps the tags, also when it is turned off in the same run', () => {
  const p = player()
  p.start()
  p.draw('quitGame')
  setKeepNews(true)
  assert.equal(keepNews(), true)
  p.start()
  p.draw('quitGame')
  assert.equal(newsTag('quitGame'), 'New')
  setKeepNews(false)
  p.start()
  assert.equal(newsTag('quitGame'), undefined)
})

test('a new installation has no tags, and the next update brings its own', () => {
  const p = player()
  p.start('1.0.2', true)
  assert.equal(newsTag('quitGame'), undefined)
  news.example = { since: '1.0.3', tag: 'New' }
  p.start('1.0.3')
  assert.deepEqual([newsTag('quitGame'), newsTag('example')], [undefined, 'New'])
  delete news.example
})

test('a fix for Linux is only marked there, and damaged data shows the tags again', () => {
  const p = player({ 'vodka.news': '{' })
  p.start()
  assert.equal(newsTag('frame_generation'), undefined)
  state.config = { linux: {} }
  assert.equal(newsTag('frame_generation'), 'Updated')
})

test('every tag belongs to an option of the launcher', () => {
  const raw = Object.keys(news).filter(key => /_/.test(key)).map(key => ({ key, advanced: true }))
  const keys = new Set([...settingsSections(raw).flatMap(section => section.keys), ...launchFields.map(field => field.key)])
  for (const key of Object.keys(news)) assert.ok(keys.has(key), key)
})

test('a search for either word lists the options, also once they are cleared', () => {
  const german = word => ({ New: 'Neu', Updated: 'Geändert' })[word]
  assert.deepEqual(['new', ' NEW ', 'neu', 'updated', 'geändert'].map(query => newsSearch(query, german)),
    ['New', 'New', 'New', 'Updated', 'Updated'])
  for (const query of ['', 'news', 'new save', 'toString']) assert.equal(newsSearch(query, german), undefined)
  const stored = {}
  const first = player(stored)
  first.start()
  first.draw('quitGame')
  player(stored).start()
  assert.equal(newsTag('quitGame'), undefined)
  assert.ok(hasNews('quitGame', 'New') && !hasNews('quitGame', 'Updated') && hasNews('rt_local_shadows', 'Updated'))
  assert.ok(!hasNews('language', 'New') && !hasNews('toString', 'New'))
  assert.ok(!hasNews('frame_generation', 'Updated'), 'an option that only changed on Linux')
})
