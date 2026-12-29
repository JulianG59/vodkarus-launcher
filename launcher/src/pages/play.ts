import { backendText } from '../backend-text'
import { defaultUpscalerMode, icons, outputSize } from '../controls'
import { buildTitle, missingBuild, otherBuild } from '../builds'
import { updateFrameMetrics } from '../frameMetrics'
import { activeConsoleProfile } from '../graphics-presets'
import { getLanguage, listSeparator, t } from '../i18n'
import {
  compactGpuName,
  displayChoice,
  el,
  formatBytes,
  formatDuration,
  formatChoiceLabel,
  isNvidiaGpu,
  replaceContent,
  selectedRuntimes,
  settingValue,
  tx,
} from '../render'
import { playWhenDone, shadersReady } from '../preparation'
import { currentFit, fitRange } from '../vram-fit'
import { ShaderStats, preparesShaders } from '../shaderStats'
import { state } from '../state'
import { type LogLine, type ProcessKind } from '../types'
import { esc } from '../ui'
import { type Page, views } from '../views'
import { consoleField } from './settings/presets'
import { firstRunPlayHint, firstRunReady, firstRunSubtitle, renderFirstRunSetup, showFirstRun, updateFirstRunActions } from './first-run'

function resetLiveMetrics(kind: ProcessKind): void {
  state.telemetry = { startedAt: Date.now(), fps: null, frameMs: null }
  if (kind === 'play') state.shaderResult = undefined
  if (kind === 'shaders') {
    state.shaderStats = new ShaderStats()
    state.shaderResult = undefined
  }
}

function ingestLogMetrics(line: LogLine): void {
  const text = line.text
  if (state.process?.active && state.process.kind === 'play') {
    updateFrameMetrics(state.telemetry, text)
  }
  if (preparesShaders(state.process) && state.shaderStats.ingest(text)) updateShaderDrawer()
}

function updateShaderDrawer(): void {
  const result = el('shader-result')
  const summary = el('shader-result-text')
  if (result && summary) {
    result.hidden = !state.shaderResult || !!state.process?.active || (state.firstRunPending && state.shaderResult.interrupted)
    if (state.shaderResult) summary.textContent = state.shaderStats.summary(state.shaderResult.interrupted, t, getLanguage())
  }
  const drawer = el('shader-drawer')
  const show = preparesShaders(state.process)
  if (drawer) drawer.hidden = !show
  const limitEl = el('shader-compile-limit')
  if (limitEl) {
    const limit = show ? state.shaderStats.compileLimit : null
    const notice = !limit ? '' : limit.reason === 'commit'
      ? state.boot?.platform?.requiredChecks.includes('setup')
        ? t('Memory is low. Worker limit reduced to {0}.', limit.workers)
        : t('Windows is near its commit limit. Worker limit reduced to {0}.', limit.workers)
      : t('Available RAM is low. Worker limit reduced to {0}.', limit.workers)
    limitEl.hidden = !notice
    if (limitEl.textContent !== notice) limitEl.textContent = notice
  }
  if (!show || !state.process) return

  const msgEl = el('shader-msg')
  const pctEl = el('shader-pct')
  const track = el('shader-track')
  const fill = el('shader-fill')
  const cTrans = el('shader-c-translated')
  const cCached = el('shader-c-cached')
  const cPipes = el('shader-c-pipelines')
  const cElapsed = el('shader-c-elapsed')

  const label = el('shader-counter-label')
  if (label) label.textContent = t(state.shaderStats.label)
  const done = state.process.done ?? state.shaderStats.done
  const total = state.process.total ?? state.shaderStats.total
  const hasDeterminate = done != null && total != null && total > 0
  const pct = hasDeterminate ? Math.min(100, Math.round((Math.min(done, total) / total) * 100)) : null

  if (msgEl) {
    if (hasDeterminate) {
      msgEl.textContent = state.shaderStats.compatibility ? t('Translating shaders in compatibility mode')
        : done >= total ? t('Finishing…') : t('Preparing shaders')
    } else if (!state.process.message || /^preparing shaders$/i.test(state.process.message.trim()) || /^starting/i.test(state.process.message.trim())) {
      msgEl.textContent = state.firstRunPending ? t('Scanning game shader archives…') : t('Scanning game shader archives (~1–2 min on first pass)…')
    } else {
      msgEl.textContent = backendText(state.process.message)
    }
  }

  if (pctEl) pctEl.textContent = pct != null ? `${pct}%` : '…'
  const eta = el('shader-eta')
  if (eta) {
    const elapsed = state.telemetry.startedAt ? Date.now() - state.telemetry.startedAt : 0
    eta.textContent = hasDeterminate && done > 0 && done < total && elapsed > 0
      ? t('About {0} left', formatDuration(Math.ceil(elapsed * (total - done) / done / 1000) * 1000))
      : hasDeterminate && done >= total ? t('Finishing…') : t('Estimating…')
  }
  if (track && fill) {
    if (pct == null) track.removeAttribute('aria-valuenow')
    else track.setAttribute('aria-valuenow', String(pct))
    track.classList.toggle('indeterminate', !hasDeterminate)
    fill.style.width = pct != null ? `${pct}%` : '34%'
  }

  if (cTrans) {
    cTrans.textContent =
      done != null && total != null ? t('{0} / {1}', done.toLocaleString(getLanguage()), total.toLocaleString(getLanguage())) : done != null ? done.toLocaleString(getLanguage()) : '—'
  }
  if (cCached) cCached.textContent = state.shaderStats.cached != null ? state.shaderStats.cached.toLocaleString(getLanguage()) : '—'
  if (cPipes) cPipes.textContent = state.shaderStats.pipelines != null ? state.shaderStats.pipelines.toLocaleString(getLanguage()) : '—'
  if (cElapsed) {
    cElapsed.textContent = state.telemetry.startedAt ? formatDuration(Date.now() - state.telemetry.startedAt) : '00:00'
  }
}

function isPlaying(): boolean {
  return !!state.process?.active && state.process.kind === 'play' && !state.process.preparing
}

export function gameFileWarning(): string {
  return state.setupChecks.some(check => check.id === 'gamefiles' && check.status === 'bad')
    ? [t('Game files'), t('Fix needed')].join(' · ')
    : ''
}

function playHeading(): [string, string] {
  if (isPlaying()) return [t('Playing'), t('Changes here apply the next time you start the game. Press F10 in game to change settings now.').replace('F10', otherBuild() ? 'F10' : (state.values?.menu_key ?? 'f10').toUpperCase())]
  if (showFirstRun()) return [t('Set up Vodkarus'), firstRunSubtitle()]
  if (preparesShaders(state.process)) {
    return [t('Preparing shaders'), state.process!.kind === 'play' || playWhenDone()
      ? t('The game starts when preparation finishes.')
      : t('You can change settings while shaders are prepared.')]
  }
  if (state.process?.crash) {
    return [t('The game closed unexpectedly'), '']
  }
  const warning = firstRunReady() && gameFileWarning()
  if (warning) return [warning, [t('System'), t('Health')].join(' → ')]
  const other = firstRunReady() && otherBuild()
  if (other) {
    return [missingBuild() ? buildTitle(other) : t('Ready to play'), t('A separate build by {0} with its own settings.', other.author)]
  }
  const gpu = compactGpuName(state.hardware?.gpu)
  const vram = state.hardware?.vramBytes
  return [firstRunReady() ? t('Ready to play') : firstRunPlayHint(), vram ? t('{0} · {1} VRAM', gpu, formatBytes(vram)) : gpu]
}

function renderFactsBarInner(): string {
  const { recommended, pending, verified } = selectedRuntimes()
  const checked = state.runtimesChecked && !!recommended.length
  const gameProblem = gameFileWarning()
  const preparing = preparesShaders(state.process)
  const ready = shadersReady()
  const fact = (id: string, status: 'ok' | 'warn' | 'idle', label: string, detail: string, action: string, button: string): string => `
    <div class="fact-item ${status}" id="fact-${id}">
      <span class="fact-mark" aria-hidden="true">${status === 'ok' ? icons.check : status === 'warn' ? icons.warn : icons.clock}</span>
      <div><h3>${esc(label)}</h3><p><bdi>${esc(detail)}</bdi></p></div>
      <button type="button" class="btn sm${id === 'shaders' && !ready ? '' : ' ghost'}" id="fact-action-${id}" ${action}
        aria-label="${esc(label)} · ${esc(button)}">${esc(button)}</button>
    </div>`
  return [
    fact('shaders', ready ? 'ok' : 'idle', t('Shaders'),
      preparing ? t('Preparing shaders') : ready ? t('Shaders ready') : t('Not checked'),
      preparing || ready ? 'data-tab="Logs"' : 'data-process="shaders"', preparing || ready ? t('Logs') : t('Prepare shaders')),
    fact('game', gameProblem ? 'warn' : 'ok', t('Game folder'), state.config.paths.gameDir,
      'data-jump-settings="launcher" data-focus-path="gameDir"', t('Change')),
    fact('runtimes', !checked ? 'idle' : pending.length ? 'warn' : 'ok', t('Runtimes'),
      checked ? t('{0}/{1} Verified', verified, recommended.length) : t('Not checked'), 'data-tab="Runtimes"', t('Show')),
  ].join('')
}

const lastFacts = new WeakMap<HTMLElement, string>()

function updateFactsBar(): void {
  const bar = el('play-facts')
  if (!bar) return
  bar.hidden = state.subTab !== 'Health'
  if (bar.hidden) return
  el('health-title')!.textContent = playHeading()[0]
  el('health-note')!.textContent = shadersReady() ? '' : t('Preparing shaders first reduces stutter in new areas.')
  const html = renderFactsBarInner()
  if (lastFacts.get(bar) !== html) {
    replaceContent(bar, html)
    lastFacts.set(bar, html)
  }
}

function graphicsParts(): string[] {
  const profile = activeConsoleProfile()
  const up = settingValue('upscaler')
  const provider = up === 'default' ? (isNvidiaGpu() ? 'dlss' : 'fsr') : up
  const mode = displayChoice('upscaler_mode')
  return [
    t(consoleField.choices!.find(([id]) => id === profile)![1]),
    provider === 'off' ? 'TAAU' :
      formatChoiceLabel(provider) + ' ' + formatChoiceLabel(mode === 'default' ? defaultUpscalerMode(state.config.launch.console) : mode),
    formatChoiceLabel(outputSize(state.config.launch.console, state.config.launch.resolution, state.hardware, state.config.launch.ultrawide)),
  ]
}

export function graphicsSummary(): string {
  return graphicsParts().join(listSeparator())
}

/** What a Play click would start, under the view. */
export function updateHomeFacts(): void {
  const host = el('home-facts')
  if (!host) return
  const other = otherBuild()
  const [profile, upscaling, output] = graphicsParts()
  const fit = currentFit()
  const preparing = preparesShaders(state.process)
  const facts: [string, string, string?][] = other ? [
    [t('Game build'), buildTitle(other)],
    ...(other.external ? [[t('Shaders'), t('From your {0} installation', other.name)] as [string, string]] : []),
    [t('Settings'), t('In its own menu')],
    [t('Saves'), t('Shared with Vodkarus')],
    [t('Mods'), t('Shared with Vodkarus')],
    // The others have a trainer or panel of their own.
    ...(['coroq', 'bogdy'].includes(other.id) ? [[t('Icarus trainer'), t('Shared with Vodkarus')] as [string, string]] : []),
  ] : [
    [t('Graphics'), [profile, upscaling].join(listSeparator())],
    [t('Display'), [output, ...(settingValue('hdr') === 'on' ? ['HDR'] : [])].join(listSeparator())],
    [t('Shaders'), preparing ? t('Preparing shaders') : shadersReady() ? t('Ready') : t('Not checked')],
    ...(fit.budget_gb ? [[t('VRAM'), fitRange(fit), fit.verdict] as [string, string, string]] : []),
  ]
  const html = facts.map(([label, value, verdict]) =>
    `<div${verdict ? ` class="${verdict}"` : ''}><dt>${esc(label)}</dt><dd><bdi>${esc(value)}</bdi></dd></div>`).join('')
  if (lastFacts.get(host) !== html) {
    host.innerHTML = html
    lastFacts.set(host, html)
  }
  el('home-hint')!.textContent = t('{0} opens the settings in the game', other ? 'F10' : (state.values.menu_key ?? 'f10').toUpperCase())
}

function updateQuickGraphics(): void {
  views.drawSettingsTabContent()
  views.updateChrome()
}

export function launchNotices(): string {
  return `
      <section id="crash-card" tabindex="-1" aria-labelledby="crash-title" hidden></section>
      <div class="update-banner" id="update-banner" role="region" aria-label="${tx('Vodkarus update')}" hidden></div>
      <div class="callout" id="shader-result" hidden>
        <p class="callout-text" id="shader-result-text" role="status"></p>
        <button type="button" class="btn sm ghost" data-action="dismiss-shader-result">${tx('Dismiss')}</button>
      </div>`
}

/** The counters of a running preparation, at the end of Play. */
export function shaderDrawer(): string {
  return `
      <div class="shader-drawer" id="shader-drawer" aria-label="${tx('Shader preparation')}" hidden>
        <div class="shader-drawer-top">
          <div class="shader-drawer-title">
            <span class="shader-drawer-msg" id="shader-msg">${tx('Starting…')}</span>
          </div>
        </div>
        <p class="callout-text" id="shader-compile-limit" role="status" hidden></p>
        <dl class="shader-counters">
          <div class="shader-counter"><dt id="shader-counter-label">${tx('Processed')}</dt><dd id="shader-c-translated">—</dd></div>
          <div class="shader-counter"><dt>${tx('Cached')}</dt><dd id="shader-c-cached">—</dd></div>
          <div class="shader-counter"><dt>${tx('Pipelines')}</dt><dd id="shader-c-pipelines">—</dd></div>
          <div class="shader-counter"><dt>${tx('Elapsed')}</dt><dd id="shader-c-elapsed">00:00</dd></div>
        </dl>
      </div>`
}

const playPage: Page = {
  render: () => state.firstRunPending ? renderFirstRunSetup() : `<h1 class="spoken-value">${tx('Play')}</h1>`,
  restoreFocus: true, update: updateFirstRunActions,
}

export {
  ingestLogMetrics,
  playPage,
  resetLiveMetrics,
  updateFactsBar,
  playHeading,
  updateQuickGraphics,
  updateShaderDrawer,
}
