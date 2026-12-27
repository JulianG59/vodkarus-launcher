// Vodkarus: relay for the reports players agree to send.
// Launcher -> this Cloudflare Worker -> a private Fluxer channel.
//
// The channel's webhook address is the secret FLUXER_WEBHOOK and never leaves
// this service. Nothing is stored or logged here, and the sender's network
// address is only used to limit how often it may send.

const MOST_BYTES = 80 * 1024
const PER_SENDER = { most: 6, ms: 60 * 60 * 1000 }
const PER_WORKER = { most: 30, ms: 60 * 1000 }
/** Senders of the last hour, in this copy of the worker only. Cloudflare drops it when it likes. */
const recent = new Map()

const answer = (status, body) => new Response(JSON.stringify(body), {
  status, headers: { 'content-type': 'application/json', 'cache-control': 'no-store' },
})

function within(key, { most, ms }, now) {
  const times = (recent.get(key) ?? []).filter(at => now - at < ms)
  if (times.length >= most) return false
  times.push(now)
  recent.set(key, times)
  if (recent.size > 5000) recent.delete(recent.keys().next().value)
  return true
}

/** One short line without anything the channel would format or ping. */
const plain = (text, most) => String(text ?? '').replace(/[`*_~|<>@#\\[\]]/g, '').replace(/\s+/g, ' ').trim().slice(0, most)

function field(report, pattern) {
  return plain(pattern.exec(report)?.[1], 120) || 'unknown'
}

function number() {
  // Without letters and digits that look alike.
  const signs = '23456789ABCDEFGHJKMNPQRSTUVWXYZ'
  return [...crypto.getRandomValues(new Uint8Array(8))].map(b => signs[b % signs.length]).join('')
}

/** The body as text, or null past the limit, whatever length the sender claimed. */
async function bounded(request) {
  if (Number(request.headers.get('content-length')) > MOST_BYTES || !request.body) return null
  const parts = []
  let size = 0
  for await (const part of request.body) {
    size += part.length
    if (size > MOST_BYTES) return null
    parts.push(part)
  }
  return new TextDecoder().decode(await new Blob(parts).arrayBuffer())
}

function checked(text) {
  let data
  try { data = JSON.parse(text) } catch { return null }
  if (!data || !['crash', 'manual'].includes(data.kind)) return null
  if (typeof data.version !== 'string' || !/^\d+\.\d+\.\d+(-[a-z0-9.]{1,16})?$/i.test(data.version)) return null
  if (typeof data.report !== 'string' || !data.report.startsWith('Vodkarus diagnostics\n')) return null
  if (data.note !== undefined && typeof data.note !== 'string') return null
  return data
}

export default {
  async fetch(request, env) {
    if (request.method !== 'POST') return answer(405, { error: 'method' })
    // The launcher sends no Origin: a web page must not be able to send for its visitors.
    if (request.headers.has('origin')) return answer(403, { error: 'origin' })
    const now = Date.now()
    if (!within(request.headers.get('cf-connecting-ip') ?? 'unknown', PER_SENDER, now)) return answer(429, { error: 'busy' })
    const text = await bounded(request)
    if (text === null) return answer(413, { error: 'size' })
    const data = checked(text)
    if (!data) return answer(400, { error: 'report' })
    if (!within('everyone', PER_WORKER, now)) return answer(429, { error: 'busy' })

    const id = number()
    const card = field(data.report, /^GPU[^:\n]*: (.+)$/m)
    const processor = field(data.report, /^Processor: (.+)$/m)
    const crash = /^Last Play failure \([^)]*\): (?!none)(.+)$/m.exec(data.report)?.[1]
    const cause = crash ? field(crash, /"id":"([^"]+)"/) : 'none'
    const note = plain(data.note, 500)
    const form = new FormData()
    form.append('payload_json', JSON.stringify({
      username: 'Vodkarus reports',
      content: [
        `**${data.kind === 'crash' ? 'Crash' : 'Report'} ${id}** - ${plain(data.version, 40)}`,
        `Card: ${card}`,
        `Processor: ${processor}`,
        `Crash: ${cause}`,
        ...(note ? [`Player: ${note}`] : []),
      ].join('\n'),
      allowed_mentions: { parse: [] },
      attachments: [{ id: 0, filename: `report-${id}.txt` }],
    }))
    form.append('files[0]', new Blob([data.report], { type: 'text/plain' }), `report-${id}.txt`)
    let sent
    try {
      const url = new URL(env.FLUXER_WEBHOOK)
      if (url.protocol !== 'https:') throw new Error('address')
      sent = await fetch(url, { method: 'POST', body: form, redirect: 'manual', signal: AbortSignal.timeout(20_000) })
    } catch {
      return answer(502, { error: 'channel' })
    }
    if (sent.status === 429) return answer(429, { error: 'busy' })
    // The channel's status helps to repair the relay and gives nothing away.
    return sent.ok ? answer(200, { id }) : answer(502, { error: 'channel', status: sent.status })
  },
}
