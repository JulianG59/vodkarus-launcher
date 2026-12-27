import { state } from './state'

// The backend validates folders, but does not inspect a cache at startup.
// Only a completed, non-legacy run for these inputs can establish readiness.
function preparationPaths(): string {
  const { gameDir, larpExe, dataDir, cacheDir, shaderReplace } = state.config.paths
  return JSON.stringify([gameDir, larpExe, dataDir, cacheDir, shaderReplace])
}

function preparationInputs(profile = state.config.launch.console): string {
  const effects = ['depth_of_field', 'vignette', 'aim_vignette', 'dark_edges', 'heat_haze']
  const { launch } = state.config
  // Balanced and Full prepare pipelines for one console (`--console`). Fast has none.
  return JSON.stringify([preparationPaths(), launch.prepareMode, launch.prepareMode === 'fast' ? null : profile,
    ...effects.map(key => state.values[key]), ...(launch.renderer === 'native' ? ['native'] : [])])
}

let activeInputs: { paths: string; settings: string; profile: string } | undefined
// Benchmark variants can use a different profile from the one currently selected.
const preparedProfiles = new Map<string, string>()
let preparedInputs: string | undefined
let launchAfter = false

// What was prepared outlives the launcher: without this every start said
// "Not checked" (#118). A new version, card or driver makes shaders anew.
const PREPARED_KEY = 'vodka.prepared-shaders'

function preparedFor(inputs: string): string {
  return JSON.stringify([state.boot.appVersion, state.hardware?.gpu, state.hardware?.driverVersion, inputs])
}

function keptPreparations(): Record<string, string> {
  try {
    const kept: unknown = JSON.parse(localStorage.getItem(PREPARED_KEY) ?? '{}')
    return kept && typeof kept === 'object' && !Array.isArray(kept) ? kept as Record<string, string> : {}
  } catch { return {} }
}

function keepPreparation(profile: string, inputs?: string): void {
  const kept = keptPreparations()
  if (inputs) kept[profile] = preparedFor(inputs)
  else delete kept[profile]
  try { localStorage.setItem(PREPARED_KEY, JSON.stringify(kept)) } catch { /* This session still knows. */ }
}

function keptReady(profile: string): boolean {
  if (!state.hardware || ['missing', 'error'].includes(state.pathStates.cacheDir.state)) return false
  return keptPreparations()[profile] === preparedFor(preparationInputs(profile))
}

function shadersReady(profile?: string): boolean {
  if (profile !== undefined) return preparedProfiles.get(profile) === preparationInputs(profile) || keptReady(profile)
  return (!!preparedInputs && preparedInputs === preparationInputs()) || keptReady(state.config.launch.console)
}

function playWhenDone(): boolean {
  return launchAfter
}

function setPlayWhenDone(value: boolean): void {
  launchAfter = value
}

function beginPreparation(): void {
  activeInputs = { paths: preparationPaths(), settings: preparationInputs(), profile: state.config.launch.console }
  preparedProfiles.delete(activeInputs.profile)
  keepPreparation(activeInputs.profile)
  preparedInputs = undefined
}

// Consume the one-shot request even on cancellation, failure or a path change.
function finishPreparation(): boolean {
  const inputs = activeInputs
  activeInputs = undefined
  const requested = launchAfter
  launchAfter = false
  const status = state.process
  if (!inputs || !status || status.active || status.kind !== 'shaders' || status.cancelled ||
      status.failed || state.stopping || state.shaderStats.compatibility ||
      status.message === 'Shader translation finished in compatibility mode') return false
  const { done, total } = state.shaderStats
  if (total != null && (!total || done == null || done < total)) return false
  if (inputs.paths !== preparationPaths()) return false
  if (state.shaderStats.newlyTranslated != null) {
    preparedInputs = inputs.settings
    preparedProfiles.set(inputs.profile, inputs.settings)
    keepPreparation(inputs.profile, inputs.settings)
  }
  return requested && state.ready && !state.cacheWrite && (!state.cacheEdit || state.cacheEdit.value === state.config.paths.cacheDir)
}

export { beginPreparation, finishPreparation, playWhenDone, setPlayWhenDone, shadersReady }
