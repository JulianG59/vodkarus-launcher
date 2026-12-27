// New and Updated tags beside the options that an update brought or changed.
// Add an option here when a release adds or changes it, and drop old releases now and then.
import { state } from './state'

type News = { since: string; tag: 'New' | 'Updated'; linux?: true }

export const news: Record<string, News> = {
  quitGame: { since: '1.0.2', tag: 'New' },
  playPage: { since: '1.0.2', tag: 'New' },
  longPage: { since: '1.0.2', tag: 'New' },
  clearNews: { since: '1.0.2', tag: 'New' },
  shadow_smoothing: { since: '1.0.2', tag: 'New' },
  rt_local_shadows: { since: '1.0.2', tag: 'Updated' },
  frame_generation: { since: '1.0.2', tag: 'Updated', linux: true },
  first_person: { since: '1.1.0', tag: 'Updated' },
  frame_rate: { since: '1.1.0', tag: 'Updated' },
  customEnv: { since: '1.1.0', tag: 'New' },
  crashReports: { since: '1.1.0', tag: 'New' },
  renderer: { since: '1.1.2', tag: 'New' },
  resizableBar: { since: '1.1.2', tag: 'New', linux: true },
}

const NEWS_KEY = 'vodka.news'
const KEEP_KEY = 'vodka.keepNews'

/** The version a player started with has no news for them. Upgrades start from ''. */
let from = ''
/** What earlier runs cleared. Tags stay until the launcher closes, so this run keeps it as it was. */
let cleared: string[] = []
const seen = new Set<string>()

const idOf = (key: string) => key + '@' + news[key].since

export function newer(a: string, b: string): boolean {
  const [x, y] = [a, b].map(version => version.split('.').map(part => Number.parseInt(part) || 0))
  for (let i = 0; i < 3; i++) if ((x[i] ?? 0) !== (y[i] ?? 0)) return (x[i] ?? 0) > (y[i] ?? 0)
  return false
}

export function keepNews(): boolean {
  try { return localStorage.getItem(KEEP_KEY) === '1' } catch { return false }
}

/** Written at once, so the tags are also gone after a crash. */
function save(): void {
  const done = keepNews() ? cleared : [...new Set([...cleared, ...seen])]
  try { localStorage.setItem(NEWS_KEY, JSON.stringify({ from, cleared: done })) } catch { /* The tags come back next time. */ }
}

export function setKeepNews(on: boolean): void {
  try { localStorage.setItem(KEEP_KEY, on ? '1' : '0') } catch { /* This session only shows the default. */ }
  save()
}

/** Once at the start, when it is known whether this is a new installation. */
export function startNews(version: string, firstRun: boolean): void {
  seen.clear()
  from = firstRun ? version : ''
  cleared = []
  try {
    const stored: unknown = JSON.parse(localStorage.getItem(NEWS_KEY) ?? 'null')
    if (stored && typeof stored === 'object') {
      const { from: start, cleared: done } = stored as { from?: unknown; cleared?: unknown }
      if (typeof start === 'string') from = start
      if (Array.isArray(done)) cleared = done.filter(id => typeof id === 'string')
    }
  } catch { /* Damaged or unavailable: show the tags once more. */ }
  save()
}

export function newsTag(key: string): News['tag'] | undefined {
  const entry = Object.hasOwn(news, key) ? news[key] : undefined
  if (!entry || (entry.linux && !state.config.linux) || !newer(entry.since, from) || cleared.includes(idOf(key))) return
  return entry.tag
}

/** Which tag a search asks for, in English or the launcher's language. */
export function newsSearch(query: string, translate: (word: string) => string): News['tag'] | undefined {
  const asked = query.trim().toLowerCase()
  return (['New', 'Updated'] as const).find(tag => asked === tag.toLowerCase() || asked === translate(tag).toLowerCase())
}

/** For the search: also what this player has cleared already. */
export function hasNews(key: string, tag: News['tag']): boolean {
  return Object.hasOwn(news, key) && news[key].tag === tag && (!news[key].linux || !!state.config.linux)
}

/** The tags in the open settings section count as seen once the player is on that page. */
export function noteNews(): void {
  if (state.tab !== 'Settings') return
  const before = seen.size
  for (const row of document.querySelectorAll<HTMLElement>('#settings-content [data-news]')) seen.add(idOf(row.dataset.news!))
  if (seen.size !== before) save()
}
