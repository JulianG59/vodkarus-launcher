// All main pages lie below each other in one scroll area, so the reader can go
// from one to the next without a stop. This module knows which page the reader is
// in, takes the main menu to a page, and keeps the place while other pages change.
// Players who prefer separate pages can show just the current one.
import { el } from './render'
import type { Tab } from './types'

/** Where a page counts as the current one: this far down the visible area. */
const LINE = 0.4

/** The last page that starts above the line, or the first one. */
export function pageAt(tops: number[], scroll: number, room: number): number {
  return Math.max(0, tops.filter(top => top <= scroll + room * LINE).length - 1)
}

let here: HTMLElement | undefined
let hereTop = 0
/** How far the reader has scrolled past the top of `here`. */
let past = 0
/** On the way to `here` after a menu click. */
let gliding = false
let glideTimer: number | undefined
let entered: (page: Tab) => void = () => {}

const FIXED_KEY = 'vodka.fixedPages'

export function fixedPages(): boolean {
  try { return localStorage.getItem(FIXED_KEY) === '1' } catch { return false }
}

const PLAY_KEY = 'vodka.hidePlay'

/** Whether the player keeps the Play page. The Play button is also in the bar of the other pages. */
export function playPageOn(): boolean {
  try { return localStorage.getItem(PLAY_KEY) !== '1' } catch { return true }
}

export function setPlayPage(on: boolean): void {
  try { localStorage.setItem(PLAY_KEY, on ? '0' : '1') } catch { /* This session only shows the default. */ }
}

const pageOf = (name: Tab) => el('page-' + name)
const canvasNow = () => el('canvas')

function topOf(page: HTMLElement, canvas: HTMLElement): number {
  return page.getBoundingClientRect().top - canvas.getBoundingClientRect().top + canvas.scrollTop
}

function remember(canvas: HTMLElement): void {
  if (!here) return
  hereTop = topOf(here, canvas)
  past = canvas.scrollTop - hereTop
}

function enter(page: HTMLElement, canvas: HTMLElement): void {
  const changed = page !== here
  here = page
  remember(canvas)
  if (changed) entered(page.dataset.page as Tab)
}

/** Another page grew or shrank. Keep the reader where they were. */
function settle(): void {
  const canvas = canvasNow()
  if (!canvas || !here?.isConnected || gliding) return
  const top = topOf(here, canvas)
  if (Math.abs(top - hereTop) > 0.5) canvas.scrollTop = top + past
  remember(canvas)
}

function follow(): void {
  const canvas = canvasNow()
  if (!canvas || !here?.isConnected || gliding) return
  past = canvas.scrollTop - hereTop
  settle()
  if (fixedPages()) return
  // A short page that the menu opened stays the current one until the reader scrolls.
  if (Math.abs(past) < 2) return
  const pages = [...canvas.querySelectorAll<HTMLElement>('[data-page]')].filter(page => !page.hidden)
  const page = pages[pageAt(pages.map(page => topOf(page, canvas)), canvas.scrollTop, canvas.clientHeight)]
  if (page) enter(page, canvas)
}

function arrive(): void {
  window.clearTimeout(glideTimer)
  if (!gliding) return
  gliding = false
  const canvas = canvasNow()
  if (!canvas || !here) return
  // Pages on the way may have changed their height meanwhile.
  canvas.scrollTop = topOf(here, canvas)
  remember(canvas)
}

/** Go to the start of a page. `smooth` scrolls through the pages in between. */
export function showPage(name: Tab, smooth = false): void {
  const canvas = canvasNow(), page = pageOf(name)
  if (!canvas || !page) return
  window.clearTimeout(glideTimer)
  here = page
  markHere(canvas)
  hereTop = topOf(page, canvas)
  past = 0
  gliding = smooth && !fixedPages() && 'onscrollend' in window && Math.abs(canvas.scrollTop - hereTop) > 1 &&
    !document.hidden && !window.matchMedia('(prefers-reduced-motion: reduce)').matches
  if (!gliding) {
    canvas.scrollTop = hereTop
    return
  }
  canvas.scrollTo({ top: hereTop, behavior: 'smooth' })
  glideTimer = window.setTimeout(arrive, 1500)
}

/** With fixed pages, only the marked one is shown. redesign.css does the rest. */
function markHere(canvas: HTMLElement): void {
  canvas.dataset.pages = fixedPages() ? 'fixed' : 'long'
  for (const page of canvas.querySelectorAll('[data-page]')) page.classList.toggle('current', page === here)
}

export function setFixedPages(on: boolean): void {
  try { localStorage.setItem(FIXED_KEY, on ? '1' : '0') } catch { /* This session only shows the default. */ }
  const canvas = canvasNow()
  if (!canvas || !here) return
  // The switch itself stays under the pointer.
  const at = canvas.scrollTop - topOf(here, canvas)
  gliding = false
  markHere(canvas)
  canvas.scrollTop = topOf(here, canvas) + at
  remember(canvas)
}

/** Show the start of the current page again if the reader is past it. */
export function backToTop(): void {
  const canvas = canvasNow()
  if (!canvas || !here) return
  if (canvas.scrollTop > topOf(here, canvas)) canvas.scrollTop = topOf(here, canvas)
  remember(canvas)
}

/** `onEnter` is told each time the reader gets into another page. */
export function watchPages(start: Tab, onEnter: (page: Tab) => void): void {
  const canvas = canvasNow()!
  here = pageOf(start)!
  markHere(canvas)
  gliding = false
  entered = onEnter
  remember(canvas)
  canvas.addEventListener('scroll', follow, { passive: true })
  canvas.addEventListener('scrollend', arrive)
  // The reader takes over from the menu.
  for (const type of ['wheel', 'touchmove']) canvas.addEventListener(type, () => { gliding = false }, { passive: true })
  // Shortcuts belong to the page in use, also when more of another one is visible.
  for (const type of ['pointerdown', 'focusin']) canvas.addEventListener(type, event => {
    const page = (event.target as Element).closest<HTMLElement>('[data-page]')
    if (page && !gliding) enter(page, canvas)
  }, true)
  const size = () => {
    canvas.style.setProperty('--view', canvas.clientHeight + 'px')
    settle()
  }
  size()
  const sizes = new ResizeObserver(size)
  sizes.observe(canvas)
  for (const page of canvas.querySelectorAll('[data-page]')) sizes.observe(page)
  // A page that draws itself again can be empty for a moment and move the others.
  new MutationObserver(settle).observe(canvas, { childList: true, subtree: true })
}
