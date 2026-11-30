<script setup lang="ts">
import { ref, onUnmounted } from 'vue'
import { withBase } from 'vitepress'
import type { Exercise, ExerciseRun } from './book-exercise.worker'

const props = defineProps<{ config: Exercise }>()
const { engine, source, file, resources = [], method } = props.config
const hasInput = source !== undefined || props.config.inputXml !== undefined
const language = { xpath: 'XPath', xquery: 'XQuery', xslt: 'XSLT', xsd: 'XSD', mcp: 'MCP' }[engine]
const program = ref(props.config.program)
const input = ref('')
const output = ref<string>()
const error = ref('')
const phase = ref<'idle' | 'loading' | 'running'>('idle')
let defaults: { program: string; source?: string; resources: Record<string, string> } | undefined
let pending: AbortController | undefined
let worker: Worker | undefined
let timer: ReturnType<typeof setTimeout> | undefined

async function readAsset(path: string, signal: AbortSignal) {
  const url = '/book/listing-data/files/' + path.split('/').map(encodeURIComponent).join('/') + '.txt'
  const response = await fetch(withBase(url), { signal })
  if (!response.ok) throw new Error('Could not load ' + path)
  return response.text()
}

function stop() {
  pending?.abort()
  pending = undefined
  worker?.terminate()
  worker = undefined
  clearTimeout(timer)
  phase.value = 'idle'
}

async function prepare() {
  if (defaults || pending) return
  const controller = new AbortController()
  pending = controller
  phase.value = 'loading'
  error.value = ''
  try {
    const [text, xml, extra] = await Promise.all([
      file ? readAsset(file, controller.signal) : props.config.program,
      source ? readAsset(source, controller.signal) : props.config.inputXml,
      Promise.all(resources.map(async path => [path, await readAsset(path, controller.signal)] as const)),
    ])
    if (controller.signal.aborted) return
    defaults = { program: text, source: xml, resources: Object.fromEntries(extra) }
    if (file) program.value = text
    input.value = xml ?? ''
  } catch (problem) {
    if (!controller.signal.aborted) error.value = problem instanceof Error ? problem.message : String(problem)
  } finally {
    if (pending === controller) stop()
  }
}

async function run() {
  if (phase.value !== 'idle') return
  await prepare()
  if (!defaults || phase.value !== 'idle') return
  error.value = ''
  output.value = undefined
  phase.value = 'running'
  try {
    worker = new Worker(new URL('./book-exercise.worker.ts', import.meta.url), { type: 'module' })
    worker.onmessage = ({ data }) => {
      output.value = data.output
      error.value = data.error ?? ''
      stop()
    }
    worker.onerror = () => {
      error.value = 'The browser could not start sxml. Try running the example again.'
      stop()
    }
    const job: ExerciseRun = { engine, program: program.value, method,
      variables: props.config.variables,
      module: props.config.module ? new URL(withBase(props.config.module), location.origin).href : undefined,
      source: hasInput ? input.value : undefined, resources: defaults.resources }
    worker.postMessage(job)
    timer = setTimeout(() => {
      error.value = 'The run timed out. Try a smaller expression or input.'
      stop()
    }, 30_000)
  } catch (problem) {
    error.value = problem instanceof Error ? problem.message : String(problem)
    stop()
  }
}

function reset() {
  program.value = defaults?.program ?? props.config.program
  input.value = defaults?.source ?? ''
  output.value = undefined
  error.value = ''
}

function open(event: Event) {
  if ((event.currentTarget as HTMLDetailsElement).open) void prepare()
}
onUnmounted(stop)
</script>

<template>
  <details class="book-exercise vp-raw" @toggle="open">
    <summary>Try it in your browser <small>{{ language }}</small></summary>
    <div class="exercise-panel">
      <label class="exercise-field">
        {{ language }}
        <textarea v-model="program" :rows="file ? 10 : 5" wrap="soft" spellcheck="false"
          :disabled="phase !== 'idle'"></textarea>
      </label>
      <details v-if="hasInput" class="exercise-input">
        <summary>Input XML <code v-if="source">{{ source }}</code></summary>
        <textarea v-model="input" rows="8" wrap="soft" spellcheck="false"
          :disabled="phase !== 'idle'" aria-label="Input XML"></textarea>
      </details>
      <div class="exercise-controls">
        <button v-if="phase === 'idle'" type="button" @click="run">Run {{ language }}</button>
        <button v-else type="button" @click="stop">Stop</button>
        <button type="button" :disabled="phase !== 'idle'" @click="reset">Reset</button>
        <span v-if="phase !== 'idle'" role="status">{{ phase === 'loading' ? 'Loading examples…' : 'Running…' }}</span>
      </div>
      <p v-if="error" class="exercise-error" role="alert">{{ error }}</p>
      <div v-if="output !== undefined">
        <strong>Result</strong>
        <pre tabindex="0" aria-label="Result">{{ output || '(empty result)' }}</pre>
      </div>
    </div>
  </details>
</template>

<style scoped>
.book-exercise {
  margin: 1rem 0 1.35rem;
  border: 1px solid var(--border-2);
  border-radius: .5rem;
  background: var(--surface-1);
}
.book-exercise > summary { margin: 0; padding: .65rem .8rem; cursor: pointer; color: var(--accent-fg); font-weight: 600; }
.book-exercise small { margin-left: .35rem; color: var(--vp-c-text-2); font-weight: 400; }
.exercise-panel { display: grid; gap: .7rem; min-width: 0; padding: .75rem; border-top: 1px solid var(--border-1); }
.exercise-field { display: grid; gap: .35rem; font-size: .85rem; font-weight: 600; }
.exercise-input summary { margin: 0 0 .35rem; cursor: pointer; font-size: .85rem; }
.exercise-input code { overflow-wrap: anywhere; }
textarea, pre {
  box-sizing: border-box;
  width: 100%;
  display: block;
  margin: 0;
  padding: .65rem;
  border: 1px solid var(--border-2);
  border-radius: .3rem;
  background: var(--surface-code);
  color: var(--code-fg);
  font: .8rem/1.5 var(--vp-font-family-mono);
  white-space: pre-wrap;
  overflow-wrap: anywhere;
}
textarea { resize: vertical; }
pre { max-height: 25rem; overflow: auto; }
.exercise-controls { display: flex; gap: .55rem; align-items: center; flex-wrap: wrap; font-size: .85rem; }
.exercise-controls button { padding: .3rem .65rem; border: 1px solid var(--border-2); border-radius: .3rem; }
.exercise-controls button:first-child { background: var(--accent); color: var(--fg-on-accent); font-weight: 600; }
.exercise-controls button:disabled { opacity: .55; }
.exercise-error { margin: 0; color: var(--vp-c-danger-1); overflow-wrap: anywhere; }
</style>
