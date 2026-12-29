import { invoke } from '@tauri-apps/api/core'
import { setNotice } from './feedback'
import { t } from './i18n'
import { saveConfig } from './persistence'
import { el, formatBytes } from './render'
import { state } from './state'
import type { BuildProgress, BuildStatus } from './types'
import { views } from './views'

/** What Play starts instead of Vodkarus, if anything. */
export function otherBuild(): BuildStatus | undefined {
  return state.builds.find(build => build.available && build.id === state.config.build)
}

/** The chosen build when Play has to download it first. */
export function missingBuild(): BuildStatus | undefined {
  const build = otherBuild()
  return build?.installed ? undefined : build
}

export function buildTitle(build: BuildStatus): string {
  return (build.name + ' ' + build.version).trimEnd()
}

export function buildActivity(): string {
  if (!state.buildDownload) return ''
  const { name, progress } = state.buildDownload
  const label = t(progress.installing ? 'Installing {0}…' : 'Downloading {0}', name)
  return progress.total ? label + ' · ' + Math.min(100, Math.floor(progress.done * 100 / progress.total)) + '%' : label
}

export function buildDownloadLabel(build: BuildStatus): string {
  return state.buildDownload ? t('Cancel') : t('Download ({0})', formatBytes(build.downloadSize))
}

export async function refreshBuilds(): Promise<void> {
  state.builds = await invoke<BuildStatus[]>('build_status')
  views.updateChrome()
}

function updateBuild(status: BuildStatus): void {
  state.builds = state.builds.map(build => build.id === status.id ? status : build)
}

export async function chooseBuild(build: string): Promise<void> {
  if (state.config.build === build) return
  state.config.build = build
  views.updateChrome()
  await saveConfig()
}

/** Starts the download, or cancels the running one. */
export async function toggleBuildDownload(build: BuildStatus): Promise<void> {
  if (state.buildDownload) return invoke<void>('cancel_build')
  setNotice()
  state.buildDownload = { name: build.name, progress: { installing: false, done: 0, total: null } }
  views.updateChrome()
  try {
    updateBuild(await invoke<BuildStatus>('install_build', { build: build.id }))
  } catch (error) {
    setNotice(error, true)
  } finally {
    state.buildDownload = undefined
    views.updateChrome()
  }
}

export function buildProgressed(progress: BuildProgress): void {
  if (!state.buildDownload) return
  state.buildDownload.progress = progress
  views.updateTopbarLiveChip()
}

export async function removeBuild(): Promise<void> {
  el('launch-menu')?.hidePopover()
  const build = otherBuild()
  if (!build) return
  try {
    updateBuild(await invoke<BuildStatus>('remove_build', { build: build.id }))
    setNotice(t('{0} removed. Your saves are still there.', build.name))
    await chooseBuild('vodkarus')
  } catch (error) {
    setNotice(error, true)
  }
  views.updateChrome()
}

/** The choice on Play, and what a click on it changes. */
export function updateBuildPicker(): void {
  const picker = el('home-build')
  if (!picker) return
  picker.hidden = !state.builds.some(build => build.available)
  const selected = otherBuild()
  for (const button of document.querySelectorAll<HTMLButtonElement>('[data-action^="build-"]')) {
    const id = button.dataset.action!.slice('build-'.length)
    button.hidden = id !== 'vodkarus' && !state.builds.some(build => build.id === id && build.available)
    button.setAttribute('aria-pressed', String(id === (selected?.id ?? 'vodkarus')))
    button.disabled = !!state.process?.active || !!state.starting || state.editingProfile || state.updateInstalling
  }
  const remove = el<HTMLButtonElement>('remove-build')
  if (!remove) return
  // One from its own launcher is that launcher's to remove.
  remove.hidden = !selected?.installed || selected.external
  remove.querySelector('span')!.textContent = t('Remove {0}', selected?.name ?? '')
}
