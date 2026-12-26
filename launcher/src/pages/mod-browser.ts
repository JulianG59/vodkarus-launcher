import { invoke } from '@tauri-apps/api/core'
import { confirmAction } from '../confirm'
import { setNotice } from '../feedback'
import { t } from '../i18n'
import {
  type ModBrowser, type ModReview, type ModSort, type ModView, renderModBrowser, renderModChoice, renderModResults, renderModReview,
} from '../mod-browser'
import { el, formatBytes } from '../render'
import { state } from '../state'
import { esc } from '../ui'
import { views } from '../views'

type Outcome = { id: string; name: string; tag: string; error: string | null }
type Progress = { name: string; done: number; total: number }

const PAGE = 40
const RECHECK = 10 * 60 * 1000
const view: ModView = { category: 'all', sort: 'popular', search: '', shown: PAGE }
const failures = new Map<string, string>()
let browser: ModBrowser | undefined
let loading = false
let busy = false
let failed = ''
let checked = 0

export function renderBrowserPane(): string {
  return `${busy ? `<div class="callout modb-progress"><span id="modb-progress" role="status">${esc(t('Downloading…'))}</span>
    <button type="button" class="btn sm" id="modb-cancel" data-action="modb-cancel">${esc(t('Cancel'))}</button></div>` : ''}
    ${renderModBrowser(browser, view, { busy, loading, error: failed, failures })}`
}

function redraw(): void {
  if (state.tab === 'Mods') views.renderPane('Mods')
}

/** Typing keeps the field and its cursor, so only the list below is drawn again. */
function redrawResults(): void {
  const results = el('modb-results')
  if (results && browser) results.innerHTML = renderModResults(browser, view, busy, failures)
}

export function wireBrowser(): void {
  const search = el<HTMLInputElement>('modb-search')
  if (search) search.oninput = () => {
    view.search = search.value
    view.shown = PAGE
    redrawResults()
  }
  // Neither event bubbles, so both are caught on the way down.
  const results = el('modb-results')
  results?.addEventListener('error', event => {
    if (event.target instanceof HTMLImageElement) event.target.remove()
  }, true)
  results?.addEventListener('load', event => {
    const image = event.target
    if (!(image instanceof HTMLImageElement)) return
    // A logo, a tall screenshot or a wide name is shown whole, the rest fills the space.
    const shape = image.naturalWidth / image.naturalHeight
    if (shape < 1.4 || shape > 2.6) image.classList.add('is-whole')
  }, true)
  if (!browser && !loading && !failed) void loadBrowser()
}

export async function loadBrowser(refresh = false): Promise<void> {
  if (loading) return
  loading = true
  if (!browser) redraw()
  try {
    browser = await invoke<ModBrowser>('browse_mods', { config: state.config, refresh })
    failed = ''
  } catch (error) {
    failed = String(error)
    if (browser) setNotice(error, true)
  } finally {
    loading = false
    redraw()
  }
}

/** Installed mods and the files on the other tab after a change. */
async function reload(): Promise<void> {
  await Promise.all([loadBrowser(), views.refreshMods()])
}

export function modProgressed({ name, done, total }: Progress): void {
  const line = el('modb-progress')
  if (line) line.textContent = `${name} · ${formatBytes(done)} / ${formatBytes(total)}`
}

async function work(action: () => Promise<void>): Promise<void> {
  if (busy) return
  busy = true
  redraw()
  try {
    await action()
  } catch (error) {
    if (!String(error).startsWith('Download canceled')) setNotice(error, true)
  } finally {
    busy = false
    await reload()
  }
}

/** The step that changes files. Play waits for it, not for the download. */
async function change(action: () => Promise<unknown>): Promise<void> {
  state.modsBusy = true
  views.updateChrome()
  try {
    await action()
  } finally {
    state.modsBusy = false
    views.updateChrome()
  }
}

async function install(id: string): Promise<void> {
  const mod = browser?.mods.find(entry => entry.id === id)
  if (!mod) return
  await work(async () => {
    const offer = await invoke<{ tag: string; files: { name: string; size: number }[] }>('mod_offer', { id })
    let asset = offer.files[0].name
    if (offer.files.length > 1) {
      const chosen = confirmAction(t('Choose a file'), renderModChoice(offer.files.map(file => ({ name: file.name, size: formatBytes(file.size) }))), t('Download'))
      let index = 0
      document.querySelectorAll<HTMLInputElement>('[name="modb-file"]').forEach(input => {
        input.onchange = () => { index = Number(input.value) }
      })
      if (!await chosen) return
      asset = offer.files[index].name
    }
    const review = await invoke<ModReview>('review_mod', { config: state.config, id, asset })
    if (!await confirmAction(t('Install {0}?', mod.name), renderModReview(review), t('Install'))) return
    await change(() => invoke('install_mod', { config: state.config, id }))
    failures.delete(id)
    setNotice(t('{0} is installed. It loads the next time you play.', mod.name))
  })
}

async function remove(id: string): Promise<void> {
  const mod = browser?.mods.find(entry => entry.id === id)
  if (!mod || !await confirmAction(t('Remove {0}?', mod.name), `<p>${esc(t('Settings you changed are kept.'))}</p>`, t('Remove'))) return
  await work(() => change(() => invoke('remove_mod', { config: state.config, id })))
}

function report(outcomes: Outcome[]): void {
  failures.clear()
  for (const { id, error } of outcomes) if (error) failures.set(id, error)
  const updated = outcomes.filter(outcome => !outcome.error)
  if (updated.length) setNotice(t('Mods updated: {0}', updated.map(mod => `${mod.name} ${mod.tag}`).join(', ')))
}

async function updateAll(): Promise<void> {
  await work(async () => {
    const outcomes = await invoke<Outcome[]>('update_mods', { config: state.config, automatic: false })
    report(outcomes)
    if (!outcomes.length) setNotice(t('All mods are up to date.'))
  })
}

/** At the start and whenever the page opens. Never while the game runs. */
export async function autoUpdateMods(): Promise<void> {
  if (busy || state.process?.active || Date.now() - checked < RECHECK) return
  checked = Date.now()
  busy = true
  try {
    const outcomes = await invoke<Outcome[]>('update_mods', { config: state.config, automatic: true })
    report(outcomes)
  } catch {
    // Without a connection, the mods simply stay as they are.
  } finally {
    busy = false
    if (browser) await reload()
  }
}

export async function setAutoUpdate(enabled: boolean): Promise<void> {
  try {
    await invoke('set_mod_auto_update', { enabled })
    if (browser) browser.autoUpdate = enabled
    if (enabled) { checked = 0; void autoUpdateMods() }
  } catch (error) {
    setNotice(error, true)
  }
  redraw()
}

export async function runBrowserAction(name: string, button?: HTMLButtonElement): Promise<void> {
  const id = button?.dataset.modId ?? ''
  const value = button?.dataset.value ?? ''
  switch (name) {
    case 'modb-install': return install(id)
    case 'modb-remove': return remove(id)
    case 'modb-page': return invoke<void>('open_mod_page', { id })
    case 'modb-update': return updateAll()
    case 'modb-cancel': return invoke<void>('cancel_mod_download')
    case 'modb-refresh': return loadBrowser(true)
    case 'modb-more': view.shown += PAGE; return redrawResults()
    case 'modb-category': view.category = value; break
    case 'modb-sort': view.sort = value as ModSort; break
  }
  view.shown = PAGE
  redraw()
}
