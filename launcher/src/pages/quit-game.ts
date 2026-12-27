// Quit Game in the game's own pause menu. It needs two add-ons by other
// authors, so nothing is downloaded until the player turns this on and agrees.
import { invoke } from '@tauri-apps/api/core'
import { confirmAction } from '../confirm'
import { flashSaved, setNotice } from '../feedback'
import { t } from '../i18n'
import { el, profileEditBlocked, tx } from '../render'
import { state } from '../state'
import { renderSwitch } from '../ui'
import { views } from '../views'

/** The versions in src-tauri/src/mods/quit_game.rs. */
const VISE = '0.9.10', NATIVE_QUIT = '0.4.4'

/** What the switch is being set to. */
let changing: boolean | undefined
let drawn = ''

export function renderQuitGameRow(): string {
  const quit = state.mods?.quitGame
  if (!quit) return ''
  const label = 'Quit Game in the pause menu'
  return `<div class="setting-row" data-row-key="quitGame">
      <div class="setting-info">
        <label class="setting-label" for="launcher-quitGame">${tx(label)}</label>
        <p class="setting-desc">${tx('Optional download. Saves, then closes the game.')}</p>
        ${quit.installed ? `<p class="setting-desc"><bdi>${quit.ownVise ? '' : `VISE ${VISE}, `}NativeQuit ${NATIVE_QUIT}</bdi></p>` : ''}
      </div>
      <div class="setting-control-cell">
        ${changing && !quit.installed ? `<span class="runtime-detail" role="status">${tx('Downloading…')}</span>` : ''}
        ${renderSwitch('launcher', 'quitGame', label, changing ?? quit.enabled, changing !== undefined)}
      </div>
    </div>`
}

/** The Mods page reads the folder, and can turn the same add-on on or off. */
export function redrawQuitGame(): void {
  const now = JSON.stringify([state.mods?.quitGame, changing])
  if (now === drawn) return
  drawn = now
  if (state.settingsTab === 'game' || state.search || state.changedOnly) views.drawSettingsTabContent()
  else views.syncSettingsCounts()
}

function question(ownVise: boolean): string {
  return `<p>${tx('This adds Quit Game to the game’s own pause menu. It needs two add-ons by other authors, which the launcher downloads from their GitHub pages:')}</p>
    <p>${ownVise ? '' : `<bdi>${tx('VISE {0} by letilav0, a mod loader (18 MB)', VISE)}</bdi><br>`}
      <bdi>${tx('NativeQuit {0} by 0xAuro, the menu entry (0.3 MB)', NATIVE_QUIT)}</bdi></p>
    <p>${ownVise
      ? tx('VISE is already installed, so its settings stay as they are. Frame generation stays off with them, unless frame_gen_compat is set to safe in vise.ini.')
      : tx('Quit Game saves and closes the game right away, without asking again. If the game cannot save, for example during a mission, it stays open. Choose Quit Game again to quit without saving.')}</p>`
}

export async function setQuitGame(enabled: boolean): Promise<void> {
  const quit = state.mods?.quitGame
  if (!quit || changing !== undefined) return
  const redraw = () => { drawn = ''; redrawQuitGame() }
  if (profileEditBlocked()) {
    setNotice(t('Stop the current operation before changing mods.'), true)
    return redraw()
  }
  if (quit.enabled === enabled) return redraw()
  if (enabled && !quit.installed &&
      (!await confirmAction(t('Download Quit Game?'), question(quit.ownVise), t('Download')) || profileEditBlocked())) return redraw()
  changing = enabled
  state.modsBusy = true
  views.renderPane('Mods')
  redraw()
  try {
    await invoke('set_quit_game', { config: state.config, enabled })
    flashSaved(t('Saved'))
  } catch (error) {
    setNotice(error, true)
  } finally {
    changing = undefined
    state.modsBusy = false
    state.runtimeAuto?.settled()
    await views.refreshMods()
    redraw()
    // The switch was locked meanwhile, which drops the focus.
    if (document.activeElement === document.body) el('launcher-quitGame')?.focus({ preventScroll: true })
  }
}
