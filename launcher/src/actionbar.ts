import { graphicsPresets, matchesPreset } from './graphics-presets'
import { gameFileWarning, graphicsSummary, playHeading } from './pages/play'
import { buildActivity, buildDownloadLabel, buildTitle, missingBuild, otherBuild } from './builds'
import { icons, pathsReady } from './controls'
import { firstRunPlayHint, firstRunReady } from './pages/first-run'
import { listSeparator, t } from './i18n'
import { updateShaderDrawer } from './pages/play'
import { playWhenDone, shadersReady } from './preparation'
import { el, formatDuration, tx } from './render'
import { scene } from './scene'
import { preparesShaders } from './shaderStats'
import { state } from './state'
import { esc } from './ui'
import { updateMenu } from './updates'

function actionbar(): string {
  return `<footer class="actionbar">
    ${updateMenu()}
    <button type="button" class="foot-status" id="foot-status" data-action="rail-status" title="${tx('Show details')}" hidden>
      <strong id="rail-status-text"></strong>
      <span id="rail-status-detail"></span>
    </button>
    <div class="shader-progress" id="shader-progress" hidden>
      <div><span id="shader-pct" class="shader-pct">…</span><span id="shader-eta"></span></div>
      <div class="progress-track indeterminate" id="shader-track" role="progressbar" aria-label="${tx('Shader preparation progress')}">
        <div class="progress-fill" id="shader-fill"></div>
      </div>
    </div>
    <label id="play-after-label" hidden>
      <input type="checkbox" id="play-after">${tx('Play when done')}
    </label>
    <div class="key-hints" id="key-hints"></div>
    <div class="launch-group">
      <button type="button" class="btn primary btn-launch" id="topbar-launch" data-action="topbar-launch" disabled>
        ${icons.play}<span>${tx('Play')}</span>
      </button>
      <button type="button" class="btn primary" id="launch-more" popovertarget="launch-menu" aria-label="${tx('More launch options')}" title="${tx('More launch options')}">${icons.chevron}</button>
      <div class="action-menu" popover id="launch-menu" role="group" aria-label="${tx('More launch options')}">
        <button type="button" data-process="play">${icons.play}<span id="launch-now">${tx('Play now (may stutter)')}</span></button>
        <button type="button" data-action="prepare-play" id="prepare-play">${icons.shaders}${tx('Prepare & play')}</button>
        <button type="button" data-process="shaders" id="prepare-only">${icons.shaders}${tx('Prepare shaders only')}</button>
        <button type="button" data-jump-settings="game">${icons.settings}${tx('Launch options')}</button>
        <button type="button" data-tab="Mods">${icons.mods}${tx('Mods')}</button>
        <button type="button" data-action="remove-build" id="remove-build" hidden>${icons.close}<span></span></button>
      </div>
    </div>
  </footer>`
}

/** Play itself: the view with a large Play button on it. It mirrors the bar, which begins below it. */
function home(): string {
  return `<div class="home" id="home">
    <div class="home-view" id="home-view">
      ${scene()}
      <button type="button" class="home-status" id="home-status" data-action="rail-status">
        <strong id="home-title"></strong>
        <span id="home-detail"></span>
      </button>
      <label class="home-after" id="home-after-label" hidden>
        <input type="checkbox" id="home-after">${tx('Play when done')}
      </label>
      <div class="home-build" id="home-build" role="group" aria-label="${tx('Game build')}" hidden>
        <button type="button" data-action="build-vodkarus">Vodkarus</button>
        <button type="button" data-action="build-coroq">Coroq</button>
        <button type="button" data-action="build-bogdy">Victory Bogdy</button>
        <button type="button" data-action="build-bogdy-original">Victory Original</button>
        <button type="button" data-action="build-tequila">Tequila</button>
      </div>
      <div class="launch-group">
        <button type="button" class="btn primary btn-launch" id="home-launch" data-action="topbar-launch" disabled></button>
        <button type="button" class="btn primary" id="home-more" popovertarget="launch-menu" aria-label="${tx('More launch options')}" title="${tx('More launch options')}">${icons.chevron}</button>
      </div>
      <div class="shader-progress" id="home-progress" hidden></div>
    </div>
    <dl class="home-facts" id="home-facts"></dl>
    <div class="home-foot">
      <button type="button" class="rail-update-btn" id="home-version" popovertarget="update-menu"></button>
      <span class="home-hint" id="home-hint"></span>
    </div>
  </div>`
}

/** Bring the large controls in line with the bar. */
export function mirrorHome(): void {
  const main = el<HTMLButtonElement>('topbar-launch'), launch = el<HTMLButtonElement>('home-launch')
  const more = el<HTMLButtonElement>('launch-more'), homeMore = el<HTMLButtonElement>('home-more')
  const progress = el('shader-progress'), homeProgress = el('home-progress')
  const after = el<HTMLInputElement>('play-after'), homeAfter = el<HTMLInputElement>('home-after')
  if (!main || !launch || !more || !homeMore || !progress || !homeProgress || !after || !homeAfter) return
  if (launch.innerHTML !== main.innerHTML) launch.innerHTML = main.innerHTML
  launch.className = main.className
  launch.disabled = main.disabled
  launch.title = main.title
  homeMore.className = more.className
  homeMore.disabled = more.disabled
  homeMore.hidden = more.hidden
  el('home-after-label')!.hidden = el('play-after-label')!.hidden
  homeAfter.checked = after.checked
  homeAfter.disabled = after.disabled
  homeProgress.hidden = progress.hidden
  if (progress.hidden) return
  const copy = progress.cloneNode(true) as HTMLElement
  for (const part of copy.querySelectorAll('[id]')) {
    part.classList.add(part.id)
    part.removeAttribute('id')
  }
  homeProgress.replaceChildren(...copy.childNodes)
}

/** What the launcher is doing, then the setup a Play click would use. */
function statusText(): [string, string] {
  const activity = activityText()
  if (activity) return [activity, '']
  if (!firstRunReady()) return [firstRunPlayHint(), '']
  const warning = gameFileWarning()
  if (warning) return [warning, [t('System'), t('Health')].join(' → ')]
  const other = otherBuild()
  if (other) return [missingBuild() ? t('Not downloaded') : t('Ready to play'), buildTitle(other)]
  const preset = graphicsPresets().find(matchesPreset)
  return [t('Ready to play'), [preset ? t(preset.label) : t('Custom'), graphicsSummary()].join(listSeparator())]
}

function activityText(): string {
  if (state.stopping) return t('Stopping…')
  if (state.process?.active) {
    if (state.process.kind === 'profile') return t('NV Profile…')
    if (preparesShaders(state.process)) return t('Preparing shaders')
    const start = state.telemetry.startedAt
    return t('Running · {0}', start ? formatDuration(Date.now() - start) : '00:00')
  }
  const download = buildActivity()
  if (download) return download
  if (state.runtimeAuto?.canceling) return t('Canceling…')
  if (state.runtimeBusy || state.runtimeAuto?.active) {
    const progress = state.runtimeProgress
    if (!progress) return t('Installing runtimes…')
    const pkg = state.packages.find(item => item.id === progress.id)
    const label = state.starting && state.runtimeAuto?.active
      ? t('Installing… then starting')
      : t('Installing {0}…', pkg ? t(pkg.title) : progress.id)
    return progress.total && progress.total > 0
      ? label + ' · ' + Math.min(100, Math.round(progress.bytes * 100 / progress.total)) + '%'
      : label
  }
  return state.starting ? t('Starting…') : ''
}

/** Play names the graphics card. Its facts already list the setup a click would use. */
function homeText(): [string, string] {
  if (state.pathStates.gameDir.detail === 'Checking…') return [t('Checking…'), '']
  return activityText() || !firstRunReady() ? statusText() : playHeading()
}

function updateTopbarLiveChip(): void {
  const show = (id: string, titleId: string, detailId: string, text: () => [string, string]) => {
    const status = el(id)
    if (!status) return
    const [title, detail] = text()
    status.hidden = false
    status.title = detail || title
    el(titleId)!.textContent = title
    el(detailId)!.textContent = detail.replace(/\d+×\d+/g, size => '\u2066' + size + '\u2069')
  }
  show('foot-status', 'rail-status-text', 'rail-status-detail', statusText)
  show('home-status', 'home-title', 'home-detail', homeText)
}

let focusAfterStart = false

function requestPlayAfterFocus(): void {
  focusAfterStart = true
}

function updateActionbar(): void {
  const main = el<HTMLButtonElement>('topbar-launch')
  if (!main) return
  const active = !!state.process?.active
  const preparing = preparesShaders(state.process)
  const playing = active && !preparing && state.process?.kind === 'play'
  // The Play handler joins an automatic download. Manual installs own the files exclusively.
  const joining = state.starting && !!state.runtimeAuto?.active && !state.runtimeAuto.canceling
  const blocked = state.editingProfile || state.stopping || (!joining && (state.starting || state.runtimeBusy)) ||
    state.updateInstalling || !!state.setupBusy || !!state.benchmarkActive
  const missing = active ? undefined : missingBuild()
  const label = missing ? buildDownloadLabel(missing) : active
    ? state.stopping ? (playing ? t('Stopping…') : t('Canceling…')) : playing ? t('Stop game') : t('Cancel')
    : joining ? t('Play now') : state.starting ? t('Starting…') : t('Play')
  main.innerHTML = `${active || (missing && state.buildDownload) ? icons.stop : missing ? icons.download : icons.play}<span>${esc(label)}</span>`
  main.classList.toggle('is-running', active)
  main.disabled = !!state.stopping || (active ? !!state.starting : !!blocked || !firstRunReady())
  main.title = !active && !firstRunReady() ? firstRunPlayHint() : ''

  const more = el<HTMLButtonElement>('launch-more')!
  more.hidden = active
  more.disabled = blocked
  more.classList.toggle('primary', !main.disabled)
  if (active) el('launch-menu')?.hidePopover()
  const now = el('launch-now')
  // Preparing shaders fills the cache of Vodkarus only.
  const other = !!otherBuild()
  for (const id of ['prepare-play', 'prepare-only']) {
    const item = el(id)
    if (item) item.hidden = other
  }
  if (now) now.textContent = missing ? label : joining ? t('Play now') : other || shadersReady() ? t('Play') : t('Play now (may stutter)')
  el<HTMLButtonElement>('prepare-play')!.disabled = !!state.runtimeBusy || !!state.runtimeAuto?.active || blocked || active || !firstRunReady() || !pathsReady('shaders', state.pathStates)
  el('shader-progress')!.hidden = !preparing
  // Native starts the game by itself.
  el('play-after-label')!.hidden = !preparing || state.process?.kind === 'play'
  const after = el<HTMLInputElement>('play-after')!
  after.checked = playWhenDone()
  after.disabled = !firstRunReady() || state.stopping
  // The launcher can receive the first process event before or after start returns.
  if (focusAfterStart && preparing && !after.disabled) {
    focusAfterStart = false
    const { activeElement } = document
    const homeMore = el('home-more')
    if (homeMore && activeElement === homeMore) mirrorHome()
    if (activeElement === document.body || activeElement === more || (homeMore && activeElement === homeMore)) {
      (activeElement === homeMore ? el('home-after')! : after).focus()
    }
  } else if (!state.starting && !playWhenDone()) {
    focusAfterStart = false
  }
  updateTopbarLiveChip()
  if (preparing) updateShaderDrawer()
  mirrorHome()
}

export { actionbar, home, requestPlayAfterFocus, updateActionbar, updateTopbarLiveChip }
