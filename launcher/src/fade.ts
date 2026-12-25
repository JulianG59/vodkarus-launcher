// Items fade in when a section is switched.

const FADE_MS = 180
const STEP_MS = 12
let stopFade: (() => void) | undefined

/** The smallest blocks worth moving on their own: rows, cards, headings, buttons. */
function visibleItems(root: Element, found: HTMLElement[] = []): HTMLElement[] {
  for (const node of root.children) {
    if (!(node instanceof HTMLElement)) continue
    const { width, height, bottom, top } = node.getBoundingClientRect()
    if (!width || !height || bottom < 0 || top > innerHeight) continue
    if (height > 130 && node.childElementCount) visibleItems(node, found)
    else found.push(node)
  }
  return found
}

/** Fade the items of `roots` in, one shortly after the other. `from` is the side they come from. */
export function fadeIn(roots: (Element | null)[], from: -1 | 0 | 1): void {
  stopFade?.()
  if (window.matchMedia('(prefers-reduced-motion: reduce)').matches) return
  const start = performance.now()
  const seen = new Set<Element>()
  const run = () => {
    const items = roots.flatMap(root => root?.isConnected ? visibleItems(root) : []).filter(item => !seen.has(item))
    const order = items.map(item => ({ item, top: item.getBoundingClientRect().top })).sort((a, b) => a.top - b.top)
    for (const [at, { item }] of (from < 0 ? order.reverse() : order).entries()) {
      seen.add(item)
      // A page that draws itself again meanwhile carries on where the fade was.
      item.animate([{ opacity: 0, translate: `0 ${from * 14}px` }, {}], {
        duration: FADE_MS, delay: Math.min(at, 8) * STEP_MS, easing: 'cubic-bezier(0.2, 0.8, 0.2, 1)', fill: 'backwards',
      }).currentTime = performance.now() - start
    }
  }
  run()
  const redraws = new MutationObserver(run)
  for (const root of roots) if (root) redraws.observe(root, { childList: true, subtree: true })
  const timer = setTimeout(() => stopFade?.(), FADE_MS + 8 * STEP_MS)
  stopFade = () => {
    clearTimeout(timer)
    redraws.disconnect()
    stopFade = undefined
  }
}
