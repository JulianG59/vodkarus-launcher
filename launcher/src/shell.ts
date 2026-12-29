import { closeDropdown, dropdownTarget, syncDropdowns } from './dropdown'
import { parents } from './pages/settings/sections'
import { requiredSetupFailure, syncRunnerControls } from './runner-settings'
import { actionbar, home, requestPlayAfterFocus, updateActionbar, updateTopbarLiveChip } from './actionbar'
import { applyGraphicsPreset, resetExperimental, undoGraphicsPreset } from './graphics-presets'
import { clearTrimUndo, handleFitAction } from './vram-fit'
import { setPlayWhenDone } from './preparation'
import { checkForUpdates, dismissUpdate, drawUpdateUi, guardRepeat, menuOpener, noteMenuOpener, placeMenu, positionUpdateMenu, showPreviousVersions, showUpdate, updateLocksClose } from './updates'
import { chooseBuild, missingBuild, otherBuild, removeBuild, toggleBuildDownload, updateBuildPicker } from './builds'
import { icons, pathsReady } from './controls'
import { refreshDisplays } from './displays'
import { flashCopied, renderNotice, setNotice, updateSyncPill } from './feedback'
import { openReport } from './reports'
import { LAUNCHER_LANGUAGES, setLanguage, t } from './i18n'
import { updateCrashCard } from './pages/crash-card'
import { refreshBindings } from './pages/keybinds'
import { resetPlaytime } from './pages/settings-launcher-rows'
import { resetRemap } from './pages/remap'
import { logsPage, renderLogActions, runLogAction } from './pages/logs'
import { benchmarkPage } from './pages/benchmark'
import { modsPage, refreshMods, runModAction } from './pages/mods'
import { gameFileWarning, launchNotices, playHeading, playPage, shaderDrawer, updateFactsBar, updateHomeFacts, updateQuickGraphics, updateShaderDrawer } from './pages/play'
import { refreshSaveSources, runSaveAction, savesPage } from './pages/saves'
import {
  drawSettingsTabContent,
  flushPendingWrites,
  refreshSettingsViewPreservingFocus,
  resetActiveSettingsTab,
  resetSetting,
  selectSettingsSection,
  syncSettingsCounts,
  settingsPage,
  toggleVramDetails,
} from './pages/settings'
import {
  installRuntimeIds,
  refreshPcChecks,
  refreshRuntimes,
  runSetupAction,
  systemPage,
} from './pages/system'
import {
  CORE_TOKEN_KEYS,
  PALETTE_PRESETS,
  THEME_TOKENS,
  applyThemeToDocument,
  buildThemeForPreset,
  contrastInkForHex,
  detectActivePreset,
  formatCssTokensSnippet,
  getPreset,
  hasCustomTokenOverrides,
  isValidHex,
  normalizeHex,
  resolveEffectiveTokens,
} from './palette'
import { fadeIn } from './fade'
import { noteNews } from './whats-new'
import { backToTop, fixedPages, playPageOn, showPage, watchPages } from './long-page'
import { changePath, pickPath, refreshReady } from './paths'
import { refreshSettings, saveConfig, scheduleColorSave } from './persistence'
import {
  dlssFgStackState,
  el,
  isBusyProcess,
  larpRootDir,
  replaceContent,
  selectedRuntimes,
  tx,
} from './render'
import { profileEditBlocked, refreshProfileControls, runProfileAction } from './profiles'
import { state } from './state'
import { drawCoreMismatch } from './core-pairing'
import { type ProcessKind, type Tab } from './types'
import { esc } from './ui'
import { connectViews, type Page } from './views'
import { invoke, isTauri } from '@tauri-apps/api/core'
import { getCurrentWindow } from '@tauri-apps/api/window'

const pages: Record<Tab, { label: string; icon: string; page: Page }> = {
  Play: { label: 'Play', icon: icons.play, page: playPage },
  Settings: { label: 'Settings', icon: icons.settings, page: settingsPage },
  Benchmark: { label: 'Benchmark', icon: icons.benchmark, page: benchmarkPage },
  Saves: { label: 'Saves', icon: icons.folder, page: savesPage },
  Mods: { label: 'Mods', icon: icons.mods, page: modsPage },
  System: { label: 'System', icon: icons.setup, page: systemPage },
  Logs: { label: 'Logs', icon: icons.console, page: logsPage },
}

const app = document.querySelector<HTMLDivElement>('#app')!
let splashStartedAt: number | null = null
let splashDismissRequested = false
let splashDismissed = false

function dismissSplashNow(): void {
  if (splashDismissed) return
  splashDismissed = true
  const splash = el('boot-splash')
  if (!splash) return
  if (window.matchMedia?.('(prefers-reduced-motion: reduce)').matches) {
    splash.remove()
    return
  }
  splash.classList.add('is-leaving')
  const cleanup = () => splash.remove()
  splash.addEventListener('transitionend', cleanup, { once: true })
  window.setTimeout(cleanup, 240)
}

function scheduleSplashDismiss(): void {
  if (!splashDismissRequested || splashDismissed) return
  if (window.matchMedia?.('(prefers-reduced-motion: reduce)').matches) {
    dismissSplashNow()
    return
  }
  if (splashStartedAt === null) return
  // Dissolve as soon as the 480ms rise completes (no extra hold).
  const remaining = Math.max(0, 490 - (performance.now() - splashStartedAt))
  window.setTimeout(dismissSplashNow, remaining)
}

function startBootSplash(): void {
  const splash = el('boot-splash')
  if (!splash || splashDismissed || splashStartedAt !== null) return
  if (window.matchMedia?.('(prefers-reduced-motion: reduce)').matches) {
    splashStartedAt = performance.now()
    scheduleSplashDismiss()
    return
  }
  const begin = () => {
    if (splashDismissed || splashStartedAt !== null) return
    splash.classList.add('is-playing')
    splashStartedAt = performance.now()
    scheduleSplashDismiss()
  }
  const kick = () => requestAnimationFrame(begin)
  if (document.visibilityState === 'hidden') {
    document.addEventListener('visibilitychange', () => {
      if (document.visibilityState !== 'hidden') kick()
    }, { once: true })
  } else {
    kick()
  }
}

function getPageTitleHtml(): string {
  return esc(state.tab === 'Play' ? playHeading()[0] : t(state.tab))
}

function getTopbarSubtitle(tab: Tab = 'Settings'): string {
  switch (tab) {
    case 'Play':
      return playHeading()[1]
    case 'System':
      return ''
    case 'Settings':
      // Launcher writes load at startup; only the in-game F10 menu applies changes live.
      if (state.process?.active && state.process.kind === 'play') {
        return t('Changes here apply the next time you start the game. Press F10 in game to change settings now.').replace('F10', (state.values?.menu_key ?? 'f10').toUpperCase())
      }
      return state.settingsTab === 'advanced' && !state.search && !state.changedOnly
        ? t('For troubleshooting and testing. The defaults are best for most players.') : ''
    case 'Mods':
      return t('Changes apply the next time you play.')
    case 'Benchmark':
      return t('Measure frame rates with VIrage and compare runs.')
    case 'Saves':
      return t('Vodkarus backs up your saves before every import or update.')
    case 'Logs':
      return ''
  }
}

function updatePaletteTrigger(): void {
  const active = detectActivePreset(state.config.theme)
  const custom = hasCustomTokenOverrides(state.config.theme)
  const preset = getPreset(active)
  const resolved = resolveEffectiveTokens(state.config.theme)
  const nameEl = el('palette-trigger-name')
  const swatchesEl = el('palette-trigger-swatches')
  if (nameEl) nameEl.textContent = custom ? t('{0} (Custom)', t(preset.name)) : t(preset.name)
  if (swatchesEl) {
    swatchesEl.innerHTML = [resolved.bg, resolved.surface, resolved.accent]
      .map(c => `<span class="swatch-dot" style="background:${c}"></span>`)
      .join('')
  }
  const chips = document.querySelectorAll<HTMLButtonElement>('.theme-chip[data-preset]')
  for (const btn of chips) {
    btn.setAttribute('aria-pressed', String(btn.dataset.preset === active && !custom))
  }
  if (nameEl || chips.length) syncSettingsCounts()
}

function updateSystemBadge(): void {
  const badge = el('nav-badge-system')
  const tab = el('tab-System')
  if (!badge || !tab) return
  const checks = state.setupChecks.filter(check => check.status === 'bad' || check.status === 'warn').length
  const runtimes = state.runtimesChecked ? selectedRuntimes().pending.length : 0
  badge.hidden = checks + runtimes === 0
  badge.textContent = String(checks + runtimes)
  if (badge.hidden) {
    tab.title = t('System')
    tab.removeAttribute('aria-description')
  } else {
    const detail = t('PC checks needing attention · {0} · Runtimes pending · {1}', checks, runtimes)
    tab.title = t('System') + ' · ' + detail
    tab.setAttribute('aria-description', detail)
  }
}

function updateChrome(): void {
  const profileSelect = el<HTMLSelectElement>('play-profile')
  const profileControls = el<HTMLFieldSetElement>('profile-controls')
  if (profileSelect) profileSelect.disabled = profileEditBlocked()
  if (profileControls) profileControls.disabled = profileEditBlocked()
  for (const name of primary) {
    const pane = el('pane-' + name)
    if (pane) pane.inert = state.editingProfile || state.updateInstalling
  }
  syncRunnerControls()
  updateSystemBadge()
  markPlace()
  const nextLaunch = el('next-launch')
  if (nextLaunch) nextLaunch.hidden = !state.process?.active || state.process.kind !== 'play'
  updateShaderDrawer()

  const consoleDot = el('nav-dot-console')
  if (consoleDot) consoleDot.hidden = !state.process?.active

  updateBuildPicker()
  updateActionbar()
  updateFactsBar()
  updateHomeFacts()
  const titleEl = el('topbar-title')
  const metaEl = el('topbar-meta')
  if (titleEl) titleEl.innerHTML = getPageTitleHtml()
  if (metaEl) metaEl.textContent = getTopbarSubtitle()
  const resetTime = el<HTMLButtonElement>('reset-playtime')
  if (resetTime) resetTime.disabled = isBusyProcess() || state.updateInstalling
  const recheck = el<HTMLButtonElement>('setup-recheck')
  if (recheck) {
    recheck.hidden = state.subTab === 'Runtimes'
    recheck.disabled = state.setupLoading || !!state.setupBusy || state.runtimeLoading || state.runtimeBusy
  }
  for (const button of document.querySelectorAll<HTMLButtonElement>('#setup-apply-all, .setup-row [data-fix]')) {
    button.disabled = !!state.setupBusy || state.setupLoading || state.runtimeBusy || state.updateInstalling || state.starting
  }
  updatePaletteTrigger()

  updateCrashCard()
  for (const name of primary) pages[drawnTab(name)].page.update?.()
  updateSyncPill()
  drawUpdateUi()

  for (const btn of document.querySelectorAll<HTMLButtonElement>('[data-process]')) {
    const kind = btn.dataset.process as ProcessKind
    const valid = pathsReady(kind, state.pathStates) && (kind === 'profile' || !requiredSetupFailure())
    const installing = !!state.runtimeAuto?.active
    btn.disabled = state.editingProfile || !!state.process?.active || state.benchmarkActive || state.runtimeBusy ||
      (kind === 'play' ? state.starting && (!installing || !!state.runtimeAuto?.canceling) : state.starting || installing) ||
      !!state.setupBusy || state.updateInstalling || !valid
    if (kind === 'shaders') {
      btn.title = valid ? t("Translate and cache the game's shaders ahead of play") : t('Finish setup to play')
    }
  }
  for (const btn of document.querySelectorAll<HTMLButtonElement>('[data-runtime]')) {
    btn.disabled = isBusyProcess() || state.runtimeBusy || !!state.runtimeAuto?.active || !!state.setupBusy || state.updateInstalling || btn.dataset.unavailable === 'true'
  }
  for (const btn of document.querySelectorAll<HTMLButtonElement>('[data-action="install-dlss-fg"]')) {
    btn.disabled = isBusyProcess() || state.runtimeBusy || !!state.runtimeAuto?.active || !!state.setupBusy || state.updateInstalling || !state.config.paths.larpExe
  }
}

function setPaletteOpen(next: boolean): void {
  state.paletteOpen = next
  const frame = el('app-frame')
  if (frame) frame.inert = next
  const drawer = el('palette-drawer')
  const backdrop = el('drawer-backdrop')
  const trigger = el('palette-trigger')
  if (drawer) {
    drawer.classList.toggle('open', next)
    drawer.setAttribute('aria-hidden', String(!next))
  }
  if (backdrop) backdrop.classList.toggle('open', next)
  if (trigger) trigger.setAttribute('aria-expanded', String(next))

  if (next) {
    drawPaletteDrawer()
    drawer?.querySelector<HTMLElement>('button, input')?.focus()
  } else {
    trigger?.focus()
  }
}

function drawPaletteDrawer(): void {
  const body = el('palette-drawer-body')
  const resetBtn = el<HTMLButtonElement>('palette-reset-btn')
  if (!body) return

  const activePreset = detectActivePreset(state.config.theme)
  const custom = hasCustomTokenOverrides(state.config.theme)
  const resolved = resolveEffectiveTokens(state.config.theme)

  const presetsHtml = PALETTE_PRESETS.map(preset => {
    const isPressed = preset.id === activePreset && !custom
    return `
      <button type="button" class="preset-card" id="preset-${preset.id}" data-preset="${preset.id}" aria-pressed="${isPressed}">
        <span class="preset-card-left">
          <span class="preset-chip" aria-hidden="true">
            <span style="background:${preset.tokens.bg}"></span>
            <span style="background:${preset.tokens.surface}"></span>
            <span style="background:${preset.tokens.accent}"></span>
          </span>
          <span>
            <span class="preset-name">${tx(preset.name)}</span><br>
            <span class="preset-tagline">${tx(preset.tagline)}</span>
          </span>
        </span>
        <span class="preset-check">${icons.check}</span>
      </button>`
  }).join('')

  const coreHtml = CORE_TOKEN_KEYS.map(key => {
    const meta = THEME_TOKENS.find(t => t.key === key)!
    const val = resolved[key]
    return `
      <div class="swatch-field">
        <span class="swatch-field-label">${tx(meta.label)}</span>
        <div class="swatch-input-row">
          <input type="color" class="swatch-picker" data-swatch-picker="${key}" value="${val}" aria-label="${tx('{0} color picker', t(meta.label))}">
          <input type="text" class="swatch-hex" data-swatch-hex="${key}" value="${val}" maxlength="7" spellcheck="false" aria-label="${tx('{0} hex', t(meta.label))}">
        </div>
      </div>`
  }).join('')

  const allTokensHtml = THEME_TOKENS.map(meta => {
    const val = resolved[meta.key]
    return `
      <div class="token-row">
        <span class="token-row-label" title="--${meta.key}">${tx(meta.label)}</span>
        <input type="color" class="swatch-picker" data-swatch-picker="${meta.key}" value="${val}" aria-label="${tx('{0} picker', t(meta.label))}">
        <input type="text" class="swatch-hex" data-swatch-hex="${meta.key}" value="${val}" maxlength="7" spellcheck="false" aria-label="${tx('{0} hex', t(meta.label))}">
      </div>`
  }).join('')

  replaceContent(body, `
    <div>
      <div class="drawer-section-label">${tx('Color Presets')}</div>
      <div class="preset-list">${presetsHtml}</div>
    </div>
    <div>
      <div class="drawer-section-label">${tx('Quick Swatches')}</div>
      <div class="swatch-grid">${coreHtml}</div>
    </div>
    <details class="tokens-disclosure" id="palette-tokens-disclosure"${state.tokensOpen ? ' open' : ''}>
      <summary>
        <span>${tx('All 14 CSS Tokens')}</span>
        <span class="chevron">${icons.chevron}</span>
      </summary>
      <div class="token-list">${allTokensHtml}</div>
    </details>`)

  if (resetBtn) {
    resetBtn.textContent = custom ? t('Reset Overrides') : t('Reset Default')
    resetBtn.disabled = !custom && activePreset === 'icarus'
  }
}

function applyTokenColorChange(tokenKey: string, hexValue: string, fromCoreAccent = false): void {
  const normalized = normalizeHex(hexValue)
  if (!isValidHex(normalized)) return

  if (detectActivePreset(state.config.theme) === 'ink') {
    const inkTokens = getPreset('ink').tokens
    state.config.theme.colors = { ...inkTokens, ...state.config.theme.colors }
  }

  state.config.theme.colors[tokenKey] = normalized

  if (fromCoreAccent && tokenKey === 'accent') {
    const autoInk = contrastInkForHex(normalized)
    state.config.theme.colors['accent-fg'] = autoInk
    for (const input of document.querySelectorAll<HTMLInputElement>(
      `[data-swatch-picker="accent-fg"], [data-swatch-hex="accent-fg"]`,
    )) {
      input.value = autoInk
      input.removeAttribute('aria-invalid')
    }
  }

  for (const input of document.querySelectorAll<HTMLInputElement>(
    `[data-swatch-picker="${CSS.escape(tokenKey)}"], [data-swatch-hex="${CSS.escape(tokenKey)}"]`,
  )) {
    if (document.activeElement !== input) input.value = normalized
    input.removeAttribute('aria-invalid')
  }

  applyThemeToDocument(state.config.theme)
  updatePaletteTrigger()

  const activePreset = detectActivePreset(state.config.theme)
  const custom = hasCustomTokenOverrides(state.config.theme)
  for (const btn of document.querySelectorAll<HTMLButtonElement>('.preset-card[data-preset]')) {
    btn.setAttribute('aria-pressed', String(btn.dataset.preset === activePreset && !custom))
  }
  const resetBtn = el<HTMLButtonElement>('palette-reset-btn')
  if (resetBtn) {
    resetBtn.textContent = custom ? t('Reset Overrides') : t('Reset Default')
    resetBtn.disabled = !custom && activePreset === 'icarus'
  }

  scheduleColorSave()
}

const primary: Tab[] = ['Play', 'Settings', 'Saves', 'Mods', 'System']
const subTabs: Partial<Record<Tab, string[]>> = {
  get System() {
    return state.boot?.platform.actions.includes('benchmark')
      ? ['Health', 'Runtimes', 'Benchmark', 'Logs']
      : ['Health', 'Runtimes', 'Logs']
  },
}

/** First-run setup is on Play, so the page is there for it in any case. */
function playShown(): boolean {
  return state.firstRunPending || playPageOn()
}

function primaryTab(): Tab {
  return state.tab === 'Logs' || state.tab === 'Benchmark' ? 'System' : state.tab
}

/** What a main page shows. System also holds the benchmark and the logs. */
function drawnTab(name: Tab): Tab {
  return name === 'System' && (state.subTab === 'Logs' || state.subTab === 'Benchmark') ? state.subTab : name
}

function sectionTabs(): string {
  return `<div class="tab-track" role="tablist" aria-label="${tx('System')}">
    <span class="ul"></span>${subTabs.System!.map(label => `<button class="tab" role="tab" aria-controls="pane-System"
      data-sub="${label}" tabindex="${state.subTab === label ? 0 : -1}" aria-selected="${state.subTab === label}">${tx(label)}</button>`).join('')}
    </div>`
}

export function selectSub(label: string): void {
  selectTab(label === 'Health' ? 'Setup' : label)
  document.querySelector<HTMLElement>('[data-sub][aria-selected=true]')?.focus({ preventScroll: true })
}

export function positionMarks(): void {
  for (const mark of document.querySelectorAll<HTMLElement>('.slab, .ul')) {
    const selected = mark.parentElement?.querySelector<HTMLElement>('[aria-selected=true]')
    mark.style.setProperty('--x', (selected ? selected.offsetLeft : 0) + 'px')
    mark.style.setProperty('--w', (selected ? selected.offsetWidth : 0) + 'px')
    // Paint the initial selection at full width. Only subsequent moves slide.
    if (selected && !mark.classList.contains('placed')) {
      mark.getBoundingClientRect()
      mark.classList.add('placed')
    }
    // Scroll only the row of tabs. scrollIntoView would also move the page.
    const track = mark.parentElement
    if (selected && track && track.scrollWidth > track.clientWidth) {
      const row = track.getBoundingClientRect(), tab = selected.getBoundingClientRect()
      track.scrollLeft += Math.min(0, tab.left - row.left) + Math.max(0, tab.right - row.right)
    }
  }
}

/** Show in the main menu and the footer where the reader is. */
function markPlace(): void {
  const canvas = el('canvas')
  if (canvas) canvas.dataset.screen = state.tab
  for (const btn of document.querySelectorAll<HTMLButtonElement>('.nav [role="tab"][data-tab]')) {
    const selected = btn.dataset.tab === primaryTab()
    btn.setAttribute('aria-selected', String(selected))
    btn.tabIndex = selected ? 0 : -1
  }
  positionMarks()
  updateHints()
  noteNews()
}

// Most players use the mouse. Name the shortcuts only once a key is used.
let usingKeyboard = false
let lastKey = 0

function setKeyboardHints(on: boolean): void {
  // Scrolling a row into view can move it under a resting pointer.
  if (on) lastKey = performance.now()
  else if (performance.now() - lastKey < 400) return
  if (usingKeyboard === on) return
  usingKeyboard = on
  updateHints()
}

document.addEventListener('keydown', event => {
  if (/^(Arrow\w+|Tab|[qer])$/i.test(event.key) && !event.ctrlKey && !event.altKey && !event.metaKey &&
      !(event.target as Element).closest('input:not([type=range],[type=checkbox]), textarea, [contenteditable]')) setKeyboardHints(true)
}, true)
for (const type of ['pointermove', 'pointerdown'] as const) {
  document.addEventListener(type, () => setKeyboardHints(false), { passive: true })
}

function updateHints(): void {
  const hints = el('key-hints')
  if (!hints) return
  const back = parents[state.settingsTab]
  hints.innerHTML = state.tab !== 'Settings' || !usingKeyboard ? '' : `
    <span><kbd>Q</kbd><kbd>E</kbd>${tx('Tab')}</span>
    <span><kbd>↑</kbd><kbd>↓</kbd>${tx('Select')}</span>
    <span><kbd>←</kbd><kbd>→</kbd>${tx('Change')}</span>
    <button data-row-reset><kbd>R</kbd>${tx('Default')}</button>
    ${back ? `<button data-settings-tab="${back}"><kbd>Esc</kbd>${tx('Back')}</button>` : ''}`
}

export function navigate(event: KeyboardEvent): boolean {
  if (event.isComposing || event.altKey || state.editingProfile) return false
  if (event.ctrlKey && /^[1-5]$/.test(event.key)) {
    const page = primary.filter(id => id !== 'Play' || playShown())[Number(event.key) - 1]
    if (page) openPage(page, true)
  } else if (!event.ctrlKey && !event.metaKey && !event.shiftKey && /^[qe]$/i.test(event.key) &&
      !(event.target as Element).closest('input:not([type=range],[type=checkbox]), textarea, select, :is([contenteditable], :popover-open)')) {
    const items = [...document.querySelectorAll<HTMLButtonElement>(`#page-${primaryTab()} .tab-track [role=tab]`)]
    if (!items.length) return false
    const index = items.findIndex(item => item.getAttribute('aria-selected') === 'true')
    items[(index + (event.key.toLowerCase() === 'q' ? -1 : 1) + items.length) % items.length].click()
  } else return false
  event.preventDefault()
  return true
}

function renderPane(...only: Tab[]): void {
  const canvas = el('canvas')
  if (!canvas) return
  canvas.dataset.sub = state.subTab
  // First-run setup takes the place of the view on Play.
  el('app-frame')!.dataset.home = String(!state.firstRunPending)
  placePlay()
  const sub = el('section-tabs')!
  // Keep the track mounted so the underline can slide and focus survives refreshes.
  if (!sub.innerHTML) sub.innerHTML = sectionTabs()
  for (const tab of sub.querySelectorAll<HTMLButtonElement>('[data-sub]')) {
    const active = tab.dataset.sub === state.subTab
    tab.tabIndex = active ? 0 : -1
    tab.setAttribute('aria-selected', String(active))
  }
  el('page-System')!.classList.toggle('is-console', state.subTab === 'Logs')

  for (const name of primary) {
    const tab = drawnTab(name)
    const pane = el('pane-' + name)
    if (!pane || (only.length && !only.includes(tab))) continue
    const { page } = pages[tab]
    const html = page.render()
    // An empty page would let the others move up while the new content is measured.
    pane.style.minHeight = pane.offsetHeight + 'px'
    if (page.restoreFocus) replaceContent(pane, html)
    else {
      closeDropdown(pane)
      pane.innerHTML = html
      syncDropdowns(pane)
    }
    page.mounted?.()
    pane.style.minHeight = ''
  }
  updateChrome()
}

async function launchProcess(kind: ProcessKind, playAfter = false): Promise<void> {
  const missing = kind === 'play' ? missingBuild() : undefined
  if (missing) return toggleBuildDownload(missing)
  // The other builds bring their own runtimes.
  const other = kind === 'play' && !!otherBuild()
  const installing = kind === 'play' && !other ? state.runtimeAuto?.active : undefined
  if (state.starting && installing) {
    const stopped = state.runtimeAuto!.stop(true)
    updateChrome()
    await stopped
    return
  }
  if (state.editingProfile || isBusyProcess() || state.setupBusy || state.runtimeBusy ||
      (kind !== 'play' && state.runtimeAuto?.active) || state.modsBusy || state.updateInstalling) return
  if (state.boot?.platform?.importPath || (kind !== 'profile' && requiredSetupFailure())) return
  if (kind === 'profile' && state.boot?.platform?.profile === false) return
  if (!pathsReady(kind, state.pathStates)) return
  if (kind === 'play') state.runtimeAuto?.beginPlay()
  state.starting = true
  updateChrome()

  try {
    // Blur starts path validation before Play or Prepare gets the click.
    // That work can still be waiting to enter the config queue.
    const revision = state.updateRevision
    const needsCache = kind !== 'profile'
    if (needsCache && state.cacheEdit && !state.cacheEdit.saved) void changePath('cacheDir', state.cacheEdit.value.trim())
    const edit = needsCache ? state.cacheEdit : undefined
    if (edit && !await edit.saved) {
      if (state.cacheEdit === edit) state.cacheEdit = undefined
      return
    }
    await flushPendingWrites()
    if (needsCache && edit !== state.cacheEdit) return
    if (revision !== state.updateRevision || state.updateInstalling || !pathsReady(kind, state.pathStates)) return
    if (kind !== 'profile' && requiredSetupFailure()) return
    // A rejected blur can finish before this click. Preserve its error and the
    // previous run's counters until launch passes validation. The first active
    // status resets the counters for the new child.
    if (!installing) setNotice()
    // Recheck edits and setup after waiting for the DLL writer to release its lock.
    if (kind === 'play' && !other && state.runtimeAuto) {
      await state.runtimeAuto.beforePlay(installing)
      await flushPendingWrites()
      if (requiredSetupFailure() || state.process?.active || state.runtimeBusy || state.setupBusy || state.updateInstalling ||
          edit !== state.cacheEdit || revision !== state.updateRevision || !pathsReady(kind, state.pathStates)) return
    }
    if (kind === 'shaders') setPlayWhenDone(playAfter)
    await invoke<void>('start_process', { config: state.config, kind, changes: {} })
  } catch (error) {
    if (kind === 'shaders') setPlayWhenDone(false)
    state.telemetry.startedAt = null
    setNotice(error, true)
  } finally {
    state.starting = false
    updateChrome()
    state.runtimeAuto?.settled()
  }
}

async function stopProcess(): Promise<void> {
  if (state.stopping || !state.process?.active) return
  setPlayWhenDone(false)
  state.stopping = true
  updateChrome()
  try {
    await invoke<void>('stop_process')
  } catch (error) {
    state.stopping = false
    setNotice(error, true)
    updateChrome()
  }
}

/** Show or hide the Play page with its entry in the menu. */
function placePlay(): void {
  const page = el('page-Play'), hidden = !playShown()
  if (!page || page.hidden === hidden) return
  page.hidden = hidden
  el('tab-Play')!.hidden = hidden
  if (hidden && state.tab === 'Play') selectTab('Settings')
  else positionMarks()
}

function normalizeTab(value: string): Tab {
  switch (value) {
    case 'Setup':
    case 'Runtimes': return 'System'
    case 'Console': return 'Logs'
    case 'Benchmark': return subTabs.System?.includes(value) ? value : 'System'
    case 'Play': return playShown() ? 'Play' : 'Settings'
    case 'Settings':
    case 'Saves':
    case 'Mods':
    case 'System':
    case 'Logs': return value
    default: return playShown() ? 'Play' : 'Settings'
  }
}

function selectTab(destination: string, focus = false, smooth = false): void {
  const next = normalizeTab(destination)
  goTo(next, destination === 'Runtimes' ? 'Runtimes'
    : next === 'Logs' || next === 'Benchmark' ? next
    : next !== 'System' || (state.tab === 'System' && !['Setup', 'Benchmark'].includes(destination)) ? state.subTab : 'Health', focus, smooth)
}

function goTo(next: Tab, sub: string, focus: boolean, smooth: boolean): void {
  const switched = sub !== state.subTab
  const turned = fixedPages() && primaryTab() !== (next === 'Logs' || next === 'Benchmark' ? 'System' : next)
  if (state.tab !== next || switched) {
    state.subTab = sub
    state.tab = next
    if (state.notice && !state.notice.error) setNotice()
    if (switched) {
      renderPane('System', 'Benchmark', 'Logs')
      fadePage()
    } else updateChrome()
    if (state.tab === 'Settings' || state.tab === 'Play') {
      void refreshSettings()
      // Both show sizes and an estimate for the display and uw-options.ini.
      void refreshDisplays()
    }
    if (state.tab === 'System') {
      void refreshPcChecks().then(updateSystemBadge)
      if (!state.runtimeBusy && !state.runtimeAuto?.active) void refreshRuntimes()
    }
    if (state.tab === 'Saves') void refreshSaveSources()
    if (state.tab === 'Mods') void refreshMods()
  }
  showPage(primaryTab(), smooth)
  if (turned) {
    // The tabs of a page that was not shown have no size to place their mark by.
    positionMarks()
    fadePage()
  }
  if (focus) el('tab-' + primaryTab())?.focus()
}

/** After switching a section of the current page. */
export function fadePage(): void {
  fadeIn([el('pane-' + primaryTab())], 1)
}

/** The main menu and its shortcuts. System keeps the section it shows. */
export function openPage(name: Tab, focus = false): void {
  goTo(drawnTab(name), state.subTab, focus, true)
}

export function redrawFilteredSettings(): void {
  drawSettingsTabContent()
  backToTop()
}

let closing = false
let closeFlushFailed = false
let closeListener: Promise<() => void> | undefined
const CLOSE_FLUSH_TIMEOUT_MS = 5000

function listenForClose(): void {
  if (closeListener || !isTauri()) return
  const appWindow = getCurrentWindow()
  if (!appWindow.onCloseRequested) return
  closeListener = appWindow.onCloseRequested(async event => {
    // Keep the JS listener permanently registered so reloading (F5/Ctrl+R) or a
    // cancelled close never leaves stale listeners blocking exit. Rust's
    // finish_close command enforces busy/update guards and calls destroy().
    event.preventDefault()
    await closeAfterSaving()
  })
  void closeListener.catch(error => {
    closeListener = undefined
    setNotice(error, true)
  })
}

async function closeAfterSaving(): Promise<void> {
  if (closing || updateLocksClose()) return
  closing = true
  let timer: ReturnType<typeof setTimeout> | undefined
  try {
    if (!closeFlushFailed) {
      await Promise.race([
        flushPendingWrites(),
        new Promise<never>((_, reject) => {
          timer = setTimeout(
            () => reject(new Error(t('Save failed'))),
            CLOSE_FLUSH_TIMEOUT_MS,
          )
        }),
      ])
    }
    if (updateLocksClose()) return
    closeFlushFailed = false
    await invoke<boolean>('finish_close')
  } catch (error) {
    closeFlushFailed = true
    setNotice(error, true)
  } finally {
    if (timer !== undefined) clearTimeout(timer)
    closing = false
  }
}

async function runAction(name: string, triggerBtn?: HTMLButtonElement): Promise<void> {
  if (name === 'manage-profiles') {
    selectTab('Settings')
    el('settings-profile-bar')?.showPopover()
    positionProfileBar()
    dropdownTarget(el('settings-profile'))?.focus()
    return
  }
  if (name.startsWith('profile-')) return runProfileAction(name)
  if (name.startsWith('modb-')) return runModAction(name, triggerBtn)
  switch (name) {
    case 'mods-refresh':
    case 'mods-link':
    case 'mods-check':
    case 'mods-open':
    case 'mods-clear':
    case 'mods-browse':
    case 'mods-select':
    case 'mods-new':
    case 'mods-rename':
    case 'mods-delete':
    case 'mods-restore':
      await runModAction(name, triggerBtn)
      break
    case 'dismiss-shader-result':
      state.shaderResult = undefined
      updateShaderDrawer()
      break
    case 'dismiss-notice':
      setNotice()
      break
    case 'view-crash':
      state.capturingBind = null
      selectTab('Setup')
      el('crash-card')?.focus()
      break
    case 'notice-open-setup':
      state.capturingBind = null
      selectTab('Setup', true)
      break
    case 'notice-open-runtimes':
      state.capturingBind = null
      selectTab('Runtimes', true)
      el(state.boot?.platform?.agility === false ? 'runtime-section' : 'package-agility')?.scrollIntoView({ block: 'nearest' })
      break
    case 'notice-pick-game':
      if (state.capturingBind) {
        state.capturingBind = null
        drawSettingsTabContent()
      }
      await pickPath('gameDir')
      break
    case 'notice-open-graphics':
      selectSettingsSection('graphics', selectTab)
      break
    case 'build-vodkarus':
    case 'build-coroq':
    case 'build-bogdy':
    case 'build-bogdy-original':
    case 'build-tequila':
      await chooseBuild(name.slice('build-'.length))
      break
    case 'remove-build':
      await removeBuild()
      break
    case 'prepare-play':
      if (!state.ready || isBusyProcess()) return
      await launchProcess('shaders', true)
      break
    case 'hero-play':
    case 'topbar-launch':
      if (state.process?.active) await stopProcess()
      else await launchProcess('play')
      break
    case 'stop-process':
      await stopProcess()
      break
    case 'rail-status':
      if (state.runtimeBusy || state.runtimeAuto?.active) {
        const id = state.runtimeProgress?.id
        selectTab('Runtimes', true)
        const row = (id && el('progress-' + id)?.closest('.runtime-row')) || el('runtime-section')
        row?.scrollIntoView({ block: 'center' })
      } else if (state.process?.active || state.process?.failed) selectTab('Logs')
      else if (!state.firstRunPending && gameFileWarning()) selectTab('Setup', true)
      else selectTab(state.firstRunPending ? 'Play' : 'Settings')
      break
    case 'open-palette':
      setPaletteOpen(!state.paletteOpen)
      break
    case 'close-palette':
      setPaletteOpen(false)
      break
    case 'win-min':
      await getCurrentWindow().minimize()
      break
    case 'win-max':
      await getCurrentWindow().toggleMaximize()
      await syncWindowMaxState()
      break
    case 'win-close':
      await closeAfterSaving()
      break
    case 'palette-reset': {
      const activePreset = detectActivePreset(state.config.theme)
      const custom = hasCustomTokenOverrides(state.config.theme)
      state.config.theme = custom ? buildThemeForPreset(activePreset) : buildThemeForPreset('icarus')
      applyThemeToDocument(state.config.theme)
      drawPaletteDrawer()
      updatePaletteTrigger()
      await saveConfig()
      break
    }
    case 'palette-copy': {
      const css = formatCssTokensSnippet(state.config.theme)
      await navigator.clipboard.writeText(css)
      if (triggerBtn) flashCopied(triggerBtn, 1600)
      break
    }
    case 'clear-search': {
      state.search = ''
      const inp = el<HTMLInputElement>('setting-search')
      if (inp) {
        inp.value = ''
        inp.focus()
      }
      redrawFilteredSettings()
      break
    }
    case 'toggle-vram':
      toggleVramDetails()
      break
    case 'trim-fit':
    case 'undo-fit':
      handleFitAction(name)
      break
    case 'graphics-preset':
      clearTrimUndo()
      applyGraphicsPreset(triggerBtn?.dataset.profile ?? '')
      break
    case 'undo-preset':
      undoGraphicsPreset()
      break
    case 'reset-experimental':
      resetExperimental()
      break
    case 'reset-remap':
      await resetRemap()
      break
    case 'install-dlss-fg':
      await installRuntimeIds(dlssFgStackState().missingIds)
      break
    case 'reload-settings':
      await refreshSettings(true)
      break
    case 'reload-bindings':
      state.capturingBind = null
      await refreshBindings(true)
      break
    case 'reset-tab':
      await resetActiveSettingsTab({ changeLanguage, changePath })
      break
    case 'reset-setting':
      if (triggerBtn?.dataset.revertKey) await resetSetting(triggerBtn.dataset.revertKey, { changeLanguage, changePath })
      break
    case 'changed-filter':
      state.changedOnly = !state.changedOnly
      redrawFilteredSettings()
      break
    case 'refresh-runtimes':
      if (!state.runtimeBusy && !state.runtimeAuto?.active) await refreshRuntimes()
      break
    case 'copy-runtime-dir': {
      const dir = larpRootDir()
      if (!dir) break
      await navigator.clipboard.writeText(dir)
      setNotice(t('Copied runtime directory path.'))
      break
    }
    case 'send-report':
      await openReport()
      break
    case 'copy-diagnostics':
    case 'report-issue':
    case 'jump-latest':
    case 'copy-logs':
    case 'clear-logs':
      await runLogAction(name, triggerBtn)
      break
    case 'open-cache': {
      if (state.updateInstalling) return
      const revision = state.updateRevision
      if (state.cacheEdit && !state.cacheEdit.saved) void changePath('cacheDir', state.cacheEdit.value.trim())
      const edit = state.cacheEdit
      if (edit) {
        const saved = await edit.saved
        if (state.cacheEdit !== edit || revision !== state.updateRevision || state.updateInstalling) return
        state.cacheEdit = undefined
        if (!saved || state.config.paths.cacheDir !== edit.value) return
      } else if (state.cacheWrite) {
        try { await state.cacheWrite.done } catch { return }
        await refreshReady()
        if (state.pathStates.cacheDir.state !== 'ok') return
        if (state.cacheEdit || revision !== state.updateRevision || state.updateInstalling) return
      }
      if (triggerBtn?.isConnected === false) return
      await invoke<void>('open_cache', { path: state.config.paths.cacheDir })
      break
    }
    case 'open-logs':
      await invoke<void>('open_logs')
      break
    case 'open-link':
      await invoke<void>('open_link', { name: triggerBtn?.dataset.link ?? '' })
      break
    case 'setup-recheck':
    case 'setup-pagefile':
    case 'setup-review':
    case 'setup-restore':
    case 'setup-fix':
    case 'setup-shader-folder':
    case 'setup-apply-all':
      await runSetupAction(name, triggerBtn)
      updateSystemBadge()
      break
    case 'reset-playtime':
      await resetPlaytime()
      break
    case 'show-saves':
      if (state.pathStates.dataDir.state !== 'ok') {
        selectSettingsSection('launcher', selectTab, 'dataDir')
      } else {
        selectTab('Saves')
        el('saves-heading')?.focus({ preventScroll: true })
      }
      break
    case 'saves-refresh':
    case 'saves-backup':
    case 'saves-restore':
    case 'saves-open':
    case 'saves-browse':
    case 'saves-import':
    case 'saves-use':
      await runSaveAction(name, triggerBtn)
      break
    case 'previous-versions':
      await showPreviousVersions()
      break
    case 'check-update':
      await checkForUpdates(true)
      break
    case 'review-update':
      showUpdate()
      break
    case 'dismiss-update':
      dismissUpdate()
      break
  }
}

async function syncWindowMaxState(): Promise<void> {
  try {
    const maximized = await getCurrentWindow().isMaximized()
    const frame = el('app-frame')
    if (frame) frame.classList.toggle('is-maximized', maximized)
    const btn = el<HTMLButtonElement>('win-max-btn')
    if (btn) {
      btn.innerHTML = maximized ? icons.winRestore : icons.winMax
      btn.setAttribute('aria-label', maximized ? t('Restore window') : t('Maximize window'))
      btn.title = maximized ? t('Restore') : t('Maximize')
    }
  } catch {
    // Ignore when running outside Tauri window context
  }
}

let shellObserver: ResizeObserver | undefined

function fitTopBar(): void {
  const top = app.querySelector<HTMLElement>('.top')
  const nav = top?.querySelector<HTMLElement>('.nav')
  if (!top || !nav) return
  // Measure only tab boxes. The animated slab and badge can extend beyond them.
  const tabs = nav.querySelectorAll<HTMLElement>('.nv:not([hidden])')
  const overflows = () => {
    const first = tabs[0].getBoundingClientRect()
    const last = tabs[tabs.length - 1].getBoundingClientRect()
    const span = Math.max(first.right, last.right) - Math.min(first.left, last.left)
    const padding = parseFloat(getComputedStyle(nav).paddingInlineStart)
    return span + 2 * padding > nav.getBoundingClientRect().width + 0.5
  }
  top.classList.remove('compact-links', 'icon-links')
  if (!overflows()) return
  top.classList.add('compact-links')
  if (overflows()) top.classList.add('icon-links')
}

/** The header shows the upper end of the sky on Play, so both need its height. */
function fitScene(): void {
  const height = el('home-view')?.offsetHeight
  if (height) el('app-frame')!.style.setProperty('--sky-height', height + 'px')
}

function positionProfileBar(): void {
  placeMenu(el('settings-profile-bar'), app.querySelector('.pf'), true)
}

function positionMenus(): void {
  positionUpdateMenu()
  placeMenu(el('launch-menu'), menuOpener('launch-menu', 'launch-more'), true)
  positionProfileBar()
}

function fitShell(): void {
  fitTopBar()
  fitScene()
  positionMarks()
  positionMenus()
}

function mountShell(): void {
  state.tab = normalizeTab(state.tab)
  listenForClose()
  window.addEventListener('resize', fitShell)
  void document.fonts.ready.then(fitShell)
  closeDropdown(app)
  app.innerHTML = `
    <div class="app-frame" id="app-frame" data-home="false">
      <div class="titlebar" data-tauri-drag-region>
        <label class="title-lang" title="${tx('Launcher Language')}">
          <svg viewBox="0 0 24 24" width="13" height="13" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.8"><circle cx="12" cy="12" r="9"/><path d="M3 12h18M12 3c2.5 2.6 3.8 5.6 3.8 9s-1.3 6.4-3.8 9c-2.5-2.6-3.8-5.6-3.8-9S9.5 5.6 12 3z"/></svg>
          <span class="title-lang-code" aria-hidden="true">${esc(state.config.language === 'auto' ? 'OS' : state.config.language.split('-')[0].toUpperCase())}</span>
          <select id="title-language" data-launcher-language="1" aria-label="${tx('Launcher Language')}">
            ${LAUNCHER_LANGUAGES.map(([code, label]) => `<option value="${esc(code)}"${state.config.language === code ? ' selected' : ''}>${esc(code === 'auto' ? t(label) : label)}</option>`).join('')}
          </select>
        </label>
        <div class="win-controls" role="group" aria-label="${tx('Window controls')}">
          <button type="button" class="win-btn" data-action="win-min" title="${tx('Minimize')}" aria-label="${tx('Minimize window')}">${icons.winMin}</button>
          <button type="button" class="win-btn" id="win-max-btn" data-action="win-max" title="${tx('Maximize')}" aria-label="${tx('Maximize window')}">${icons.winMax}</button>
          <button type="button" class="win-btn close" data-action="win-close" title="${tx('Close')}" aria-label="${tx('Close window')}">${icons.winClose}</button>
        </div>
      </div>

      <header class="top" data-tauri-drag-region>
        <div class="brand" data-tauri-drag-region><img class="brand-mark" src="/brand/icon.svg" alt="" width="36" height="36" draggable="false"><b data-tauri-drag-region>VODKARUS</b><span class="brand-build" data-tauri-drag-region>GTA VI</span></div>
        <nav class="nav" role="tablist" aria-label="${tx('Primary views')}">
          <span class="slab"></span>
          ${primary.map(id => `<button class="nv" id="tab-${id}" role="tab" data-tab="${id}" aria-controls="page-${id}"
            aria-selected="${id === primaryTab()}">${tx(id)}
            ${id === 'System' ? '<span class="badge" id="nav-badge-system" aria-hidden="true" hidden></span>' : ''}
          </button>`).join('')}
        </nav>
        <div class="grow" data-tauri-drag-region></div>
        <button type="button" class="hub-link" data-action="open-link" data-link="discord" aria-label="${tx('Join Discord')}" title="${tx('Join the Vodkarus Discord')}">
          ${icons.discord}<span>${tx('Join Discord')}</span>
        </button>
      </header>
      <div class="notices" id="notices">
        <div class="notice error" id="core-mismatch" role="alert" hidden></div>
        <div class="notice" id="notice" role="status" hidden></div>
        <div class="launch-notices">${launchNotices()}</div>
      </div>
      <main class="canvas" id="canvas">
        <section class="page" id="page-Play" data-page="Play" role="tabpanel" aria-labelledby="tab-Play">
          <div class="page-title" aria-hidden="true">${tx('Play')}</div>
          <div class="pane" id="pane-Play"></div>
          ${home()}
          ${shaderDrawer()}
        </section>
        <div class="after-play">
          <section class="page" id="page-Settings" data-page="Settings" role="tabpanel" aria-labelledby="tab-Settings">
            <div class="page-title" aria-hidden="true">${tx('Settings')}</div>
            <div class="pane" id="pane-Settings"></div>
          </section>
          <section class="page" id="page-Saves" data-page="Saves" role="tabpanel" aria-labelledby="tab-Saves">
            <div class="page-title" aria-hidden="true">${tx('Saves')}</div>
            <div class="pane" id="pane-Saves"></div>
          </section>
          <section class="page" id="page-Mods" data-page="Mods" role="tabpanel" aria-labelledby="tab-Mods">
            <div class="page-title" aria-hidden="true">${tx('Mods')}</div>
            <div class="pane" id="pane-Mods"></div>
          </section>
          <section class="page" id="page-System" data-page="System" role="tabpanel" aria-labelledby="tab-System">
            <div class="page-title" aria-hidden="true">${tx('System')}</div>
            <div id="section-tabs" class="tabs"></div>
            ${renderLogActions()}
            <div class="pane" id="pane-System"></div>
          </section>
          ${actionbar()}
        </div>
      </main>
      <div class="update-banner" id="update-progress" role="status" hidden></div>
    </div>

    <div class="drawer-backdrop" id="drawer-backdrop"></div>
    <aside class="palette-drawer" id="palette-drawer" role="dialog" aria-modal="true" aria-label="${tx('Palette Studio')}" aria-hidden="true">
      <div class="drawer-head">
        <span class="drawer-head-title">${icons.palette}<span>${tx('Palette Studio')}</span></span>
        <button type="button" class="btn sm icon-only ghost" data-action="close-palette" aria-label="${tx('Close Palette Studio')}">${icons.close}</button>
      </div>
      <div class="drawer-body" id="palette-drawer-body"></div>
      <div class="drawer-foot">
        <button type="button" class="btn sm" id="palette-reset-btn" data-action="palette-reset">${tx('Reset')}</button>
        <button type="button" class="btn sm primary" data-action="palette-copy">${icons.copy}<span>${tx('Copy CSS Tokens')}</span></button>
      </div>
    </aside>`

  if (state.coreMismatch) drawCoreMismatch()
  for (const id of ['play-after', 'home-after']) el<HTMLInputElement>(id)!.onchange = event => {
    setPlayWhenDone((event.target as HTMLInputElement).checked)
    updateChrome()
  }
  const menu = el('update-menu')!
  menu.addEventListener('beforetoggle', drawUpdateUi)
  menu.addEventListener('toggle', event => {
    positionUpdateMenu()
    // Opening the version menu is the check. Known updates are offered at once.
    if ((event as ToggleEvent).newState === 'open' && !state.updateInfo?.updateAvailable) void checkForUpdates(true)
  })
  // Toggle events do not bubble, but they can be caught on the way down.
  app.addEventListener('toggle', positionMenus, true)
  app.addEventListener('click', event => noteMenuOpener(event.target as Element), true)
  el('canvas')!.addEventListener('scroll', positionMenus, { passive: true })
  watchPages(primaryTab(), page => {
    state.tab = drawnTab(page)
    markPlace()
  })
  shellObserver?.disconnect()
  shellObserver = new ResizeObserver(entries => {
    if (entries.some(entry => entry.target !== menu)) fitShell()
    else positionMenus()
  })
  shellObserver.observe(app.querySelector('.top')!)
  shellObserver.observe(menu)
  // The System badge widens the menu, which moves every item in Arabic.
  shellObserver.observe(app.querySelector('.nav')!)
  shellObserver.observe(el('home-view')!)
  fitShell()
  for (const menu of app.querySelectorAll<HTMLElement>('.action-menu')) {
    menu.onclick = event => {
      const button = (event.target as Element).closest('button')
      if (button && button.id !== 'menu-check') {
        menu.hidePopover()
        if (button.id === 'prepare-play' && event.detail === 0) requestPlayAfterFocus()
        menuOpener(menu.id, menu.id === 'update-menu' ? 'rail-update-btn' : 'launch-more')?.focus({ preventScroll: true })
      }
    }
  }
  app.onkeydown = event => {
    if ((event.target as Element).closest('#update-menu, .rail-update-btn, #update-banner, [data-action="previous-versions"]')) guardRepeat(event)
  }
}

function playBrandIntro(): void {
  splashDismissRequested = true
  startBootSplash()
  scheduleSplashDismiss()
}

async function changeLanguage(value: string): Promise<void> {
  const revision = state.updateRevision
  const scroll = el('canvas')?.scrollTop ?? 0
  const preference = await setLanguage(value, state.boot.systemLanguage)
  if (!preference || revision !== state.updateRevision) return
  state.config.language = preference
  state.saveFlashText = ''
  if (state.notice && !state.notice.error) state.notice = undefined
  state.paletteOpen = false
  mountShell()
  renderPane()
  showPage(primaryTab())
  renderNotice()
  void syncWindowMaxState()
  const canvas = el('canvas')
  if (canvas) canvas.scrollTop = scroll
  dropdownTarget(el('launcher-language'))?.focus({ preventScroll: true })
  void saveConfig().catch(() => { /* saveConfig already reports errors. */ })
}

connectViews({
  renderPane,
  changePath,
  refreshProfileControls,
  updateChrome,
  updateTopbarLiveChip,
  updateQuickGraphics,
  updateFactsBar,
  drawSettingsTabContent,
  syncSettingsCounts,
  refreshSettingsViewPreservingFocus,
  refreshMods,
})

export {
  app,
  applyTokenColorChange,
  changeLanguage,
  checkForUpdates,
  drawPaletteDrawer,
  drawUpdateUi,
  getTopbarSubtitle,
  launchProcess,
  mountShell,
  playBrandIntro,
  renderPane,
  runAction,
  selectTab,
  setPaletteOpen,
  startBootSplash,
  syncWindowMaxState,
  updateChrome,
  updatePaletteTrigger,
  updateSystemBadge,
  updateTopbarLiveChip,
}
