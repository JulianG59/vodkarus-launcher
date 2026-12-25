import { type Paths, type Tab } from './types'

type Page = {
  render(): string
  restoreFocus?: boolean
  mounted?(): void
  update?(): void
}

// Bound by the shell before bootstrap. Async operations can request a redraw
// without importing the shell or depending on another page's implementation.
type Views = {
  /** Without names, all pages. */
  renderPane(...pages: Tab[]): void
  refreshProfileControls(): void
  updateChrome(): void
  changePath(key: keyof Paths | 'mfgUnlocker', value: string, allowed?: () => boolean): Promise<boolean>
  updateTopbarLiveChip(): void
  updateQuickGraphics(): void
  updateFactsBar(): void
  drawSettingsTabContent(): void
  syncSettingsCounts(): void
  refreshSettingsViewPreservingFocus(): void
  refreshMods(): Promise<void>
}

let views: Views

function connectViews(callbacks: Views): void {
  views = callbacks
}

export { connectViews, type Page, views }
