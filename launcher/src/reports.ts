// Reports about crashes, sent only with the player's yes. See src-tauri/src/reports.rs.
import { invoke } from '@tauri-apps/api/core'
import { buildDiagnostics, type DiagnosticStatus } from './api/diagnostics'
import { setNotice } from './feedback'
import { t } from './i18n'
import { tx } from './render'
import { state } from './state'

const KEY = 'vodka.crashReports'
/** A game that crashes at every start says the same each time. */
const MOST_CRASHES = 3
let sentCrashes = 0
/** Without storage the answer holds until the launcher closes. */
let answer: boolean | undefined

/** Whether the player said yes or no, or undefined before the question. */
export function crashReports(): boolean | undefined {
  try {
    const stored = localStorage.getItem(KEY)
    if (stored === '1' || stored === '0') return stored === '1'
  } catch { /* Only this session's answer is known. */ }
  return answer
}

export function setCrashReports(on: boolean): void {
  answer = on
  try { localStorage.setItem(KEY, on ? '1' : '0') } catch { /* Asked again next time. */ }
}

function toast(text: string): void {
  document.getElementById('diagnostics-toast')?.remove()
  const node = document.createElement('div')
  node.id = 'diagnostics-toast'
  node.setAttribute('role', 'status')
  document.body.append(node)
  node.textContent = text
  window.setTimeout(() => node.remove(), 6000)
}

function failure(error: unknown): string {
  return String(error) === 'report-busy'
    ? t('Too many reports were sent. Try again later.')
    : t('The report could not be sent. Check your internet connection and try again.')
}

async function send(kind: 'crash' | 'manual', note: string, report: string): Promise<void> {
  const id = await invoke<string>('send_report', { kind, note, report })
  toast(t('Report sent. Its number is {0}.', id))
}

/** The report itself, read before the dialog offers to send it. */
function reportView(label: string): string {
  return `<details class="report-view"><summary>${tx(label)}</summary><pre dir="ltr" tabindex="0">…</pre></details>`
}

function open(html: string): HTMLDialogElement {
  const dialog = document.createElement('dialog')
  dialog.className = 'save-confirm report-dialog'
  dialog.setAttribute('aria-labelledby', 'report-heading')
  dialog.innerHTML = html
  // A key held since the page behind must not answer the question.
  dialog.onkeydown = event => {
    if (event.repeat && (event.key === 'Enter' || event.key === ' ')) event.preventDefault()
  }
  dialog.addEventListener('close', () => dialog.remove(), { once: true })
  document.body.append(dialog)
  return dialog
}

const CONTENT = 'It contains your graphics card, processor, memory, Windows version, settings, frame rate and the last lines of the log. User names, folder paths and network addresses are removed. Saves, screenshots and mod files are never sent.'

/** Asks once, at the first start of a version that can send reports. Closing the question is a no. */
export function askForReports(): void {
  if (!state.boot.reports || state.firstRunPending || crashReports() !== undefined || document.querySelector('dialog[open]')) return
  const dialog = open(`<form method="dialog">
    <h2 id="report-heading">${tx('Help fix crashes?')}</h2>
    <p>${tx('When the game crashes, the launcher can send a report to the developers of Vodkarus. Nothing is sent without your yes.')}</p>
    <p>${tx(CONTENT)}</p>
    <p>${tx('Reports go through a relay at Cloudflare to a private channel of the developers. You can change your answer at any time under Settings → Launcher.')}</p>
    ${reportView('Show an example report')}
    <div class="version-actions">
      <button class="btn sm" value="no" autofocus>${tx('No thanks')}</button>
      <button class="btn sm" value="yes">${tx('Yes, send crash reports')}</button>
    </div>
  </form>`)
  const details = dialog.querySelector('details')!
  details.addEventListener('toggle', () => {
    void buildDiagnostics(state.config).catch(String).then(text => { details.querySelector('pre')!.textContent = text })
  }, { once: true })
  dialog.addEventListener('close', () => {
    setCrashReports(dialog.returnValue === 'yes')
    const input = document.getElementById('launcher-crashReports') as HTMLInputElement | null
    if (input) input.checked = dialog.returnValue === 'yes'
  }, { once: true })
  dialog.showModal()
}

/** Sends a report by hand, whatever the player answered before. The text shown is the text sent. */
export async function openReport(): Promise<void> {
  if (!state.boot.reports || document.querySelector('dialog[open]')) return
  const report = await buildDiagnostics(state.config)
  if (document.querySelector('dialog[open]')) return
  const dialog = open(`<form method="dialog">
    <h2 id="report-heading">${tx('Send a report')}</h2>
    <p>${tx(CONTENT)}</p>
    <label for="report-note">${tx('What happened? (optional)')}</label>
    <textarea id="report-note" maxlength="500" rows="3"></textarea>
    ${reportView('Show the report')}
    <p role="alert" class="report-error"></p>
    <div class="version-actions">
      <button class="btn sm" value="cancel">${tx('Cancel')}</button>
      <button type="button" class="btn sm primary" id="report-send">${tx('Send')}</button>
    </div>
  </form>`)
  dialog.querySelector('pre')!.textContent = report
  const button = dialog.querySelector<HTMLButtonElement>('#report-send')!
  button.onclick = async () => {
    button.disabled = true
    try {
      await send('manual', dialog.querySelector('textarea')!.value, report)
      dialog.close()
    } catch (error) {
      dialog.querySelector('.report-error')!.textContent = failure(error)
      button.disabled = false
    }
  }
  dialog.showModal()
}

/** After a game that ended badly. Sends nothing before the player's yes. */
export async function reportCrash(status: DiagnosticStatus): Promise<void> {
  if (!state.boot.reports || crashReports() !== true || status.active || status.kind !== 'play' || !status.crash) return
  // Task Manager ends a game with code 1, and nothing in the log says why.
  if (status.crash.id === 'unknown' && status.crash.exitCode === 1) return
  if (sentCrashes >= MOST_CRASHES) return
  sentCrashes++
  try {
    await send('crash', '', await buildDiagnostics(state.config))
  } catch (error) {
    if (!state.notice) setNotice(failure(error), true)
  }
}
