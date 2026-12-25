import { invoke } from '@tauri-apps/api/core'
import { setNotice } from './feedback'
import { t } from './i18n'
import { saveConfig } from './persistence'
import { el, formatBytes } from './render'
import { state } from './state'
import type { CoroqProgress, CoroqStatus } from './types'
import { views } from './views'

export function coroqSelected(): boolean {
  return !!state.coroq?.available && state.config.build === 'coroq'
}

/** Play has to download Coroq first. */
export function coroqMissing(): boolean {
  return coroqSelected() && !state.coroq!.installed
}

export function coroqActivity(): string {
  const progress = state.coroqProgress
  if (!progress) return ''
  const label = progress.installing ? t('Installing Coroq…') : t('Downloading Coroq…')
  return progress.total ? label + ' · ' + Math.min(100, Math.floor(progress.done * 100 / progress.total)) + '%' : label
}

export function coroqDownloadLabel(): string {
  return state.coroqProgress ? t('Cancel') : t('Download ({0})', formatBytes(state.coroq!.downloadSize))
}

export async function refreshCoroq(): Promise<void> {
  state.coroq = await invoke<CoroqStatus>('coroq_status')
  views.updateChrome()
}

export async function chooseBuild(build: string): Promise<void> {
  if (state.config.build === build) return
  state.config.build = build
  views.updateChrome()
  await saveConfig()
}

/** Starts the download, or cancels the running one. */
export async function toggleCoroqDownload(): Promise<void> {
  if (state.coroqProgress) return invoke<void>('cancel_coroq')
  setNotice()
  state.coroqProgress = { installing: false, done: 0, total: null }
  views.updateChrome()
  try {
    state.coroq = await invoke<CoroqStatus>('install_coroq')
  } catch (error) {
    setNotice(error, true)
  } finally {
    state.coroqProgress = undefined
    views.updateChrome()
  }
}

export function coroqProgressed(progress: CoroqProgress): void {
  if (!state.coroqProgress) return
  state.coroqProgress = progress
  views.updateTopbarLiveChip()
}

export async function removeCoroq(): Promise<void> {
  el('launch-menu')?.hidePopover()
  try {
    state.coroq = await invoke<CoroqStatus>('remove_coroq')
    setNotice(t('Coroq removed. Your saves are still there.'))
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
  picker.hidden = !state.coroq?.available
  const selected = coroqSelected()
  for (const button of document.querySelectorAll<HTMLButtonElement>('[data-action^="build-"]')) {
    const own = (button.dataset.action === 'build-coroq') === selected
    button.setAttribute('aria-pressed', String(own))
    button.disabled = !!state.process?.active || !!state.starting || state.editingProfile || state.updateInstalling
  }
  const remove = el<HTMLButtonElement>('coroq-remove')
  if (remove) remove.hidden = !selected || !state.coroq?.installed
}
