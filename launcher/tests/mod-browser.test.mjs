import assert from 'node:assert/strict'
import { registerHooks } from 'node:module'
import test from 'node:test'

registerHooks({
  resolve(specifier, context, next) {
    return next(/^(\.\/locales\/|\.\/(controls|ui|i18n)$)/.test(specifier) ? specifier + '.ts' : specifier, context)
  },
})
const { findMods, renderModBrowser, renderModChoice, renderModReview } = await import('../src/mod-browser.ts')

const mod = (id, extra = {}) => ({
  id, name: id, repo: 'o/' + id, category: 'fun', likes: 0, works: 0, tested: 0, summary: '', image: '', logo: '', licence: 'MIT', archived: false,
  listedAt: '2026-12-01', tag: 'v1', releasedAt: '2026-12-02T10:00:00Z', ...extra,
})
const browser = (mods, extra = {}) => ({ mods, offline: false, autoUpdate: true, installed: {}, ...extra })
const view = extra => ({ category: 'all', sort: 'popular', search: '', shown: 40, ...extra })
const ids = (list, v) => findMods(list, view(v)).map(entry => entry.id)

test('search, category and order find the right mods', () => {
  const list = browser([
    mod('a', { likes: 1, listedAt: '2026-12-09', summary: 'A radio for the car' }),
    mod('b', { likes: 5, category: 'menus', releasedAt: '2026-12-20T00:00:00Z' }),
    mod('c', { likes: 5 }),
  ], { installed: { c: 'v1' } })
  assert.deepEqual(ids(list), ['b', 'c', 'a'])
  assert.deepEqual(ids(list, { sort: 'newest' }), ['a', 'b', 'c'])
  assert.deepEqual(ids(list, { sort: 'updated' }), ['b', 'a', 'c'])
  assert.deepEqual(ids(list, { category: 'menus' }), ['b'])
  assert.deepEqual(ids(list, { category: 'installed' }), ['c'])
  assert.deepEqual(ids(list, { search: ' CAR  radio ' }), ['a'])
})

test('what others wrote is text, never markup', () => {
  const evil = '<img src=x onerror=alert(1)>'
  const list = browser([mod('x"y', { name: evil, summary: evil, tag: evil, licence: evil, repo: evil, image: 'https://a/"' + evil, logo: evil })])
  const html = renderModBrowser(list, view({ search: '' }), { busy: false, failures: new Map([['x"y', evil]]) }) +
    renderModReview({ tag: evil, asset: evil, skipped: [evil], addsVise: false, files: [{ root: 'mods', path: evil, exists: true }] }) +
    renderModChoice([{ name: evil, size: '1 KB' }])
  assert.doesNotMatch(html, /<img(?! class="modb-(?:cover|logo)-image" src="[^"<>]*" alt="" loading="lazy" decoding="async" referrerpolicy="no-referrer">)/)
  assert.doesNotMatch(html, /data-mod-id="x"y"/)
})

test('each mod offers what can be done with it', () => {
  const list = browser([mod('new'), mod('same'), mod('old', { tag: 'v2' })], { installed: { same: 'v1', old: 'v1' } })
  const html = renderModBrowser(list, view(), { busy: false })
  const row = id => html.split('<article').find(part => part.includes(`data-mod-id="${id}"`))
  assert.match(row('new'), /modb-install[^]*Install/)
  assert.doesNotMatch(row('new'), /modb-remove/)
  assert.doesNotMatch(row('same'), /data-action="modb-install"/)
  assert.match(row('same'), /modb-remove/)
  assert.match(row('old'), /data-action="modb-install"[^]*<\/svg>Update</)
  assert.match(html, /Update all \(1\)/)
  const busy = renderModBrowser(list, view(), { busy: true })
  assert.match(busy, /data-action="modb-install"[^>]*disabled/)
  assert.doesNotMatch(busy, /data-action="modb-page"[^>]*disabled/)
})

test('long lists are drawn in steps', () => {
  const list = browser(Array.from({ length: 90 }, (_, at) => mod('m' + at)))
  const html = renderModBrowser(list, view(), { busy: false })
  assert.equal(html.match(/<article/g).length, 40)
  assert.match(html, /Show more \(50\)/)
})
