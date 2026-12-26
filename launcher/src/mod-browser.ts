import { icons } from './controls'
import { t } from './i18n'
import { esc, renderSwitch } from './ui'

export type ModListing = {
  id: string; name: string; repo: string; category: string; likes: number; works: number; tested: number
  summary: string; image: string; logo: string; licence: string; archived: boolean; listedAt: string; tag: string; releasedAt: string
}
export type ModBrowser = {
  mods: ModListing[]; offline: boolean; autoUpdate: boolean
  /** Installed version by mod. */
  installed: Record<string, string>
}
export type ModSort = 'popular' | 'newest' | 'updated' | 'name'
export type ModView = { category: string; sort: ModSort; search: string; shown: number }
export type ModReview = {
  tag: string; asset: string; skipped: string[]; addsVise: boolean
  files: { root: 'mods' | 'plugins' | 'scripts'; path: string; exists: boolean }[]
}

const CATEGORIES: [string, string][] = [
  ['all', 'All'], ['installed', 'Installed'], ['menus', 'Menus'], ['fun', 'Gameplay'], ['graphics', 'Graphics'],
  ['fixes', 'Fixes'], ['hooks', 'Loaders'], ['multiplayer', 'Multiplayer'], ['other', 'Other'],
]
const SORTS: [ModSort, string][] = [['popular', 'Popular'], ['updated', 'Last updated'], ['newest', 'New'], ['name', 'Name']]

export function outdated(mod: ModListing, installed: Record<string, string>): boolean {
  return Object.hasOwn(installed, mod.id) && installed[mod.id] !== mod.tag
}

export function findMods(browser: ModBrowser, view: ModView): ModListing[] {
  const words = view.search.toLowerCase().split(/\s+/).filter(Boolean)
  const found = browser.mods.filter(mod => {
    if (view.category === 'installed' ? !Object.hasOwn(browser.installed, mod.id)
      : view.category !== 'all' && mod.category !== view.category) return false
    const text = `${mod.name} ${mod.repo} ${mod.summary}`.toLowerCase()
    return words.every(word => text.includes(word))
  })
  const by: Record<ModSort, (a: ModListing, b: ModListing) => number> = {
    popular: (a, b) => b.likes - a.likes,
    newest: (a, b) => b.listedAt.localeCompare(a.listedAt),
    updated: (a, b) => b.releasedAt.localeCompare(a.releasedAt),
    name: (a, b) => a.name.localeCompare(b.name),
  }
  return found.sort((a, b) => by[view.sort](a, b) || a.name.localeCompare(b.name))
}

/** The letter stays when there is no picture, or it does not load. */
function picture(url: string, kind: 'cover' | 'logo'): string {
  if (!url) return ''
  const src = kind === 'logo' ? `${url}${url.includes('?') ? '&' : '?'}s=96` : url
  return `<img class="modb-${kind}-image" src="${esc(src)}" alt="" loading="lazy" decoding="async" referrerpolicy="no-referrer">`
}

function card(mod: ModListing, browser: ModBrowser, busy: boolean, failed?: string): string {
  const id = esc(mod.id)
  const has = Object.hasOwn(browser.installed, mod.id)
  const old = outdated(mod, browser.installed)
  const button = (action: string, label: string, icon: string, style = '') =>
    `<button type="button" class="btn sm ${style}" id="modb-${action}-${id}" data-action="modb-${action}" data-mod-id="${id}"
      aria-label="${esc(label + ' · ' + mod.name)}" title="${esc(label)}" ${action !== 'page' && busy ? 'disabled' : ''}>${icon}${
      style.includes('icon-only') ? '' : esc(label)}</button>`
  const author = mod.repo.split('/')[0]
  const category = CATEGORIES.find(([key]) => key === mod.category)?.[1]
  const facts = [
    mod.tested ? t('Works for {0} of {1}', mod.works, mod.tested) : '',
    mod.releasedAt.slice(0, 10),
    mod.archived ? t('No longer maintained') : '',
  ].filter(Boolean)
  return `<article class="modb-card${has ? ' is-installed' : ''}">
    <div class="modb-cover">
      ${picture(mod.image, 'cover')}
      ${category ? `<span class="modb-tag">${esc(t(category))}</span>` : ''}
      <span class="modb-likes">♥ ${mod.likes}</span>
    </div>
    <div class="modb-body">
      <div class="modb-title">
        <span class="modb-logo" aria-hidden="true">${esc([...mod.name][0]?.toUpperCase() ?? '')}${picture(mod.logo, 'logo')}</span>
        <div>
          <h3 title="${esc(mod.name)}"><bdi>${esc(mod.name)}</bdi></h3>
          <p title="${esc(mod.repo)}"><bdi dir="ltr">${esc(author)}</bdi> · <bdi dir="ltr">${esc(mod.tag)}</bdi></p>
        </div>
      </div>
      <p class="modb-summary" dir="auto" title="${esc(mod.summary)}">${esc(mod.summary)}</p>
      ${failed ? `<p class="mod-failure">${esc(t(failed))}</p>` : ''}
      <p class="modb-facts" title="${esc(mod.licence)}">${facts.map(fact => `<span>${esc(fact)}</span>`).join('')}</p>
    </div>
    <div class="modb-buttons">
      ${!has ? button('install', t('Install'), icons.download, 'primary')
        : old ? button('install', t('Update'), icons.download, 'primary')
          : `<span class="modb-ok">${icons.check}${esc(t('Installed'))}</span>`}
      ${has ? button('remove', t('Remove'), icons.trash, 'icon-only') : ''}
      ${button('page', t('Open page'), icons.external, 'icon-only')}
    </div>
  </article>`
}

export function renderModResults(browser: ModBrowser, view: ModView, busy: boolean, failures: Map<string, string> = new Map()): string {
  const found = findMods(browser, view)
  if (!found.length) return `<p class="mod-note">${esc(t('No mods found.'))}</p>`
  return `<div class="modb-grid">${found.slice(0, view.shown).map(mod => card(mod, browser, busy, failures.get(mod.id))).join('')}</div>` +
    (found.length > view.shown ? `<button type="button" class="btn modb-more" id="modb-more" data-action="modb-more">${esc(t('Show more ({0})', found.length - view.shown))}</button>` : '')
}

export function renderModTabs(browsing: boolean): string {
  const tab = (name: string, label: string, on: boolean) =>
    `<button type="button" class="btn" id="modb-tab-${name}" data-action="modb-tab-${name}" aria-pressed="${on}">${esc(label)}</button>`
  return `<div class="modb-tabs" role="group" aria-label="${esc(t('Mods'))}">
    ${tab('browse', t('Find mods'), browsing)}${tab('files', t('My mods'), !browsing)}</div>`
}

export function renderModBrowser(browser: ModBrowser | undefined, view: ModView, options: {
  busy: boolean; loading?: boolean; error?: string; failures?: Map<string, string>
}): string {
  const { busy, loading, error, failures } = options
  if (!browser) return `<p class="mod-note" role="status">${esc(loading ? t('Loading the mod list…') : t(error ?? ''))}</p>
    ${loading ? '' : `<button type="button" class="btn" id="modb-refresh" data-action="modb-refresh">${icons.refresh}${esc(t('Refresh'))}</button>`}`
  const waiting = browser.mods.filter(mod => outdated(mod, browser.installed)).length
  const chips = (kind: string, list: readonly (readonly [string, string])[], current: string) => list.map(([key, label]) =>
    `<button type="button" class="btn sm" id="modb-${kind}-${key}" data-action="modb-${kind}" data-value="${key}"
      aria-pressed="${key === current}">${esc(t(label))}</button>`).join('')
  const count = Object.keys(browser.installed).length
  return `<div class="modb-bar">
      <label class="modb-search">${icons.search}<input class="input" type="search" id="modb-search" maxlength="80" autocomplete="off" spellcheck="false"
        placeholder="${esc(t('Search mods'))}" aria-label="${esc(t('Search mods'))}" value="${esc(view.search)}"></label>
      <label class="modb-auto"><span>${esc(t('Update automatically'))}</span>${renderSwitch('modb', 'auto', 'Update automatically', browser.autoUpdate, busy)}</label>
      <button type="button" class="btn${waiting ? ' primary' : ''}" id="modb-update" data-action="modb-update" ${busy || !count ? 'disabled' : ''}>${
        icons.refresh}${esc(waiting ? t('Update all ({0})', waiting) : t('Check for updates'))}</button>
    </div>
    <div class="modb-filters">
      <div class="modb-chips" role="group" aria-label="${esc(t('Category'))}">${chips('category', CATEGORIES, view.category)}</div>
      <div class="modb-chips" role="group" aria-label="${esc(t('Sort by'))}"><span>${esc(t('Sort by'))}</span>${chips('sort', SORTS, view.sort)}</div>
    </div>
    ${browser.offline ? `<p class="callout">${esc(t('The mod list is unreachable. This is the last known one.'))}</p>` : ''}
    <div id="modb-results">${renderModResults(browser, view, busy, failures)}</div>
    <footer class="modb-foot">
      <p>${esc(t('Vodkarus and Coroq load the same mods.'))} ${esc(t('Mods are made by other people and run with full access to your PC. Only install what you trust.'))}</p>
      <p>${esc(t('List: portwatch-vi.xyz. Files come from each author’s GitHub release.'))}</p>
      <button type="button" class="btn sm" id="modb-refresh" data-action="modb-refresh" ${busy ? 'disabled' : ''}>${esc(t('Reload the list'))}</button>
    </footer>`
}

export function renderModReview(review: ModReview): string {
  const files = review.files.slice(0, 200)
  const skipped = review.skipped.slice(0, 20)
  return `<bdi class="mod-path" dir="ltr">${esc(review.asset)} · ${esc(review.tag)}</bdi>
    <ul class="modb-files" dir="ltr">${files.map(file => `<li><span>${esc(file.root)}\\${esc(file.path.replaceAll('/', '\\'))}</span>${
      file.exists ? `<small>${esc(t('replaces'))}</small>` : ''}</li>`).join('')}${
      review.files.length > files.length ? `<li>+ ${review.files.length - files.length}</li>` : ''}</ul>
    ${review.addsVise ? `<p>${esc(t('This mod needs VISE. It is installed too.'))}</p>` : ''}
    ${skipped.length ? `<details><summary>${esc(t('Not installed: {0}', review.skipped.length))}</summary>
      <ul class="modb-files" dir="ltr">${skipped.map(name => `<li>${esc(name)}</li>`).join('')}</ul>
      <p>${esc(t('If the mod does not work, follow the author’s own setup.'))}</p></details>` : ''}
    <p>${esc(t('Settings you changed are kept.'))}</p>`
}

export function renderModChoice(files: { name: string; size: string }[]): string {
  return `<div class="modb-choice" role="radiogroup" aria-label="${esc(t('Choose a file'))}">${files.map((file, index) =>
    `<label><input type="radio" name="modb-file" value="${index}"${index ? '' : ' checked'}><bdi dir="ltr">${esc(file.name)}</bdi><small>${esc(file.size)}</small></label>`).join('')}</div>`
}
