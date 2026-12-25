import assert from 'node:assert/strict'
import { registerHooks } from 'node:module'
import test from 'node:test'

registerHooks({
  resolve(specifier, context, next) {
    // Only the element lookup of render.ts is needed here.
    if (specifier === './render') return { url: 'data:text/javascript,export const el = id => document.getElementById(id)', shortCircuit: true }
    return next(specifier, context)
  },
})
const { backToTop, fixedPages, pageAt, setFixedPages, showPage, watchPages } = await import('../src/long-page.ts')

/** A scroll area of 600 with pages below each other, as far as long-page.ts looks at it. */
function setup(heights, fixed = false) {
  const heard = {}, places = [], observers = {}, stored = { 'vodka.fixedPages': fixed ? '1' : '0' }
  const shown = name => canvas.dataset.pages !== 'fixed' || pages.find(page => page.dataset.page === name)?.current
  const canvas = {
    dataset: {}, clientHeight: 600, at: 0, isConnected: true, style: { setProperty() {} }, smooth: [],
    get scrollTop() { return this.at },
    set scrollTop(value) { this.at = Math.max(0, Math.min(value, Object.keys(heights).filter(shown).reduce((sum, key) => sum + heights[key], 0) - 600)) },
    scrollTo({ top }) { this.smooth.push(top) },
    getBoundingClientRect: () => ({ top: 72 }),
    addEventListener(type, handler) { (heard[type] ??= []).push(handler) },
    querySelectorAll: () => pages,
  }
  const names = Object.keys(heights)
  const top = name => names.slice(0, names.indexOf(name)).filter(shown).reduce((sum, key) => sum + heights[key], 0)
  const pages = names.map(name => ({
    dataset: { page: name }, isConnected: true, closest() { return this }, classList: { toggle(_, on) { this.page.current = on } },
    getBoundingClientRect: () => ({ top: 72 + top(name) - canvas.at }),
  }))
  for (const page of pages) page.classList.page = page
  Object.assign(globalThis, {
    localStorage: { getItem: key => stored[key] ?? null, setItem: (key, value) => { stored[key] = value } },
    document: { hidden: false, getElementById: id => id === 'canvas' ? canvas : pages.find(page => 'page-' + page.dataset.page === id) },
    window: { onscrollend: null, matchMedia: () => ({ matches: false }), clearTimeout() {}, setTimeout: () => 1 },
    ResizeObserver: class { constructor(run) { observers.size = run } observe() {} },
    MutationObserver: class { constructor(run) { observers.redraw = run } observe() {} },
  })
  watchPages('Play', page => places.push(page))
  const send = (type, event = {}) => heard[type].forEach(handler => handler(event))
  return { canvas, heights, places, pages, observers, send, scroll(at) { canvas.scrollTop = at; send('scroll') } }
}
const heights = () => ({ Play: 600, Settings: 2800, Saves: 460, Mods: 200, System: 600 })

test('the page that reaches the upper part of the window is the current one', () => {
  const tops = [0, 600, 3400, 3860]
  assert.deepEqual([0, 359, 360, 3159, 3160, 9000].map(at => pageAt(tops, at, 600)), [0, 0, 1, 1, 2, 3])
})

test('scrolling runs through all pages without a stop and tells which one it is', () => {
  const s = setup(heights())
  for (let at = 0; at <= 4060; at += 100) s.scroll(at)
  assert.deepEqual(s.places, ['Settings', 'Saves', 'Mods', 'System'])
  for (let at = 4060; at >= 0; at -= 100) s.scroll(at)
  assert.deepEqual(s.places.slice(4), ['Mods', 'Saves', 'Settings', 'Play'])
})

test('a page that changes its height does not move the one in use', () => {
  const s = setup(heights())
  s.scroll(3500)
  s.heights.Settings = 1800
  s.observers.redraw()
  assert.equal(s.canvas.scrollTop, 2500)
  s.heights.Settings = 2800
  s.observers.size()
  assert.equal(s.canvas.scrollTop, 3500)
  s.heights.System = 900
  s.observers.size()
  assert.equal(s.canvas.scrollTop, 3500, 'a change below is not noticed')
  assert.deepEqual(s.places, ['Saves'])
})

test('code that scrolls a row into view is not undone by a redraw', () => {
  const s = setup(heights())
  showPage('Settings')
  s.canvas.scrollTop = 1500
  s.observers.redraw()
  assert.equal(s.canvas.scrollTop, 1500)
})

test('the menu scrolls to a page, which stays the current one however short it is', () => {
  const s = setup(heights())
  showPage('Mods', true)
  assert.deepEqual(s.canvas.smooth, [3860])
  // On the way, neither the menu nor a page that changes gets in between.
  s.scroll(1000)
  s.heights.Saves = 500
  s.observers.size()
  assert.equal(s.canvas.scrollTop, 1000)
  assert.deepEqual(s.places, [])
  s.canvas.scrollTop = 3860
  s.send('scrollend')
  assert.equal(s.canvas.scrollTop, 3900, 'it ends at the page, wherever that is by now')
  s.send('scroll')
  assert.deepEqual(s.places, [])
  s.scroll(3910)
  assert.deepEqual(s.places, ['System'])
})

test('the wheel takes over from the menu', () => {
  const s = setup(heights())
  showPage('System', true)
  s.send('wheel')
  s.scroll(700)
  assert.deepEqual(s.places, ['Settings'])
  s.send('scrollend')
  assert.equal(s.canvas.scrollTop, 700)
})

test('without smooth scrolling the page is there at once', () => {
  const s = setup(heights())
  globalThis.window.matchMedia = () => ({ matches: true })
  showPage('Saves', true)
  assert.deepEqual([s.canvas.scrollTop, s.canvas.smooth.length], [3400, 0])
})

test('using a control makes its page the current one', () => {
  const s = setup(heights())
  s.scroll(200)
  s.send('pointerdown', { target: s.pages[1] })
  assert.deepEqual(s.places, ['Settings'])
  assert.equal(s.canvas.scrollTop, 200)
})

test('switching a section returns to the start of the page only from further down', () => {
  const s = setup(heights())
  s.scroll(1500)
  backToTop()
  assert.equal(s.canvas.scrollTop, 600)
  s.scroll(400)
  backToTop()
  assert.equal(s.canvas.scrollTop, 400)
})

test('fixed pages show one at a time, and scrolling never leaves it', () => {
  const s = setup(heights(), true)
  assert.equal(s.canvas.dataset.pages, 'fixed')
  assert.deepEqual(s.pages.filter(page => page.current).map(page => page.dataset.page), ['Play'])
  showPage('Settings', true)
  assert.deepEqual([s.canvas.scrollTop, s.canvas.smooth.length], [0, 0], 'the menu switches at once')
  s.scroll(2200)
  assert.deepEqual(s.places, [])
  showPage('Saves')
  assert.deepEqual(s.pages.filter(page => page.current).map(page => page.dataset.page), ['Saves'])
  assert.equal(s.canvas.scrollTop, 0)
})

test('switching between both keeps the place in the page', () => {
  const s = setup(heights())
  s.scroll(1500)
  setFixedPages(true)
  assert.equal(fixedPages(), true)
  assert.deepEqual([s.canvas.dataset.pages, s.canvas.scrollTop], ['fixed', 900])
  setFixedPages(false)
  assert.deepEqual([s.canvas.dataset.pages, s.canvas.scrollTop], ['long', 1500])
})

test('a hidden page is passed over', () => {
  const s = setup(heights())
  s.pages[0].hidden = true
  s.heights.Play = 0
  s.scroll(100)
  assert.deepEqual(s.places, ['Settings'])
  s.scroll(0)
  assert.deepEqual(s.places, ['Settings'], 'the start is Settings, not the hidden page')
})
