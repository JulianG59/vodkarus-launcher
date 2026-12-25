// The evening sky behind the header, drawn from the theme's --sky-* colours.
// It fills Play. The header keeps the uppermost part of the same sky.
const fronds = 'M0 0C-30 -26 -74 -26 -104 4C-70 -8 -34 -4 0 0M0 0C-22 -44 -62 -62 -96 -50C-58 -42 -26 -22 0 0' +
  'M0 0C-4 -46 18 -78 52 -88C30 -58 14 -30 0 0M0 0C26 -34 66 -40 98 -20C62 -18 28 -10 0 0' +
  'M0 0C34 -8 70 8 84 40C58 14 28 6 0 0M0 0C-26 4 -56 24 -62 56C-44 26 -22 10 0 0'

function palm(x: number, y: number, size: number, flip = 1): string {
  return `<g transform="translate(${x} ${y}) scale(${size * flip} ${size})"><path d="M-6 0C-2 70 -14 150 -34 236H-8C6 150 10 70 6 0Z"/><path d="${fronds}"/></g>`
}

// x, width and height of each tower on the far shore.
const towers = [[330, 64, 70], [398, 46, 112], [446, 58, 84], [508, 40, 138], [552, 66, 96], [622, 50, 64], [676, 74, 46]]
const shore = 352

function bay(): string {
  const windows = towers.filter(([, , height]) => height > 60).flatMap(([x, , height]) =>
    [0, 1, 2, 3, 4, 5].filter(at => (x + at) % 4)
      .map(at => `<rect x="${x + 9 + at % 3 * 13}" y="${shore - height + 12 + Math.floor(at / 3) * 16}" width="5" height="7"/>`))
  const glints = [250, 190, 220, 130, 160, 84, 60]
    .map((width, at) => `<rect x="${560 - width / 2 + at % 2 * 16}" y="${shore + 10 + at * 15}" width="${width}" height="6" rx="3"/>`)
  return `<svg class="scene-bay" viewBox="0 0 1040 470" preserveAspectRatio="xMidYMax slice">
    <defs><linearGradient id="sea" x1="0" y1="0" x2="0" y2="1"><stop class="sea-far" offset="0"/><stop class="sea-near" offset="1"/></linearGradient></defs>
    <circle class="sun" cx="560" cy="290" r="138"/>
    <path class="cloud" d="M0 118C120 96 210 128 340 112C300 134 160 146 0 142ZM700 84C820 64 930 92 1040 78V104C940 112 820 108 700 84ZM120 196C220 184 300 202 392 194C330 212 210 214 120 196Z"/>
    <g class="town">${towers.map(([x, width, height]) => `<rect x="${x}" y="${shore - height}" width="${width}" height="${height}"/>`).join('')}
      <path d="M-900 352V326C-600 306 -300 330 0 318C110 300 210 322 330 330V352ZM750 352V326C850 306 950 320 1040 304C1300 322 1600 300 1940 326V352Z"/></g>
    <g class="lit">${windows.join('')}</g>
    <rect fill="url(#sea)" x="-900" y="${shore}" width="2840" height="118"/>
    <g class="glint">${glints.join('')}</g>
    <g class="near">${palm(118, 168, 1.22)}${palm(938, 136, 1.35, -1)}</g><g class="nearer">${palm(1006, 238, 0.95, -1)}</g>
  </svg>`
}

export function scene(): string {
  return `<div class="scene" aria-hidden="true">${bay()}</div>`
}
