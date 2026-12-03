<script setup lang="ts">
import { ref, onMounted, onUnmounted } from 'vue'
import { withBase } from 'vitepress'
import CodeEditor from './CodeEditor.vue'
import { exerciseRuntime } from './book-exercise-runtime'
import type { Exercise, ExerciseMessage, ExerciseRun } from './book-exercise.worker'

const props = defineProps<{
  config: Exercise; expanded?: boolean; alternateXml?: string; alternateIsValid?: boolean; resultLabel?: string
}>()
const { engine, source, file, resources = [], method } = props.config
const hasInput = source !== undefined || props.config.inputXml !== undefined
const language = { xpath: 'XPath', xquery: 'XQuery', xslt: 'XSLT', xsd: 'XSD', mcp: 'MCP' }[engine]
const xmlProgram = engine === 'xsd' || engine === 'xslt'
const programRows = props.expanded
  ? Math.max(5, Math.min(16, props.config.program.split('\n').length + 1)) : file ? 10 : 5
const program = ref(props.config.program)
const input = ref(props.config.inputXml ?? '')
const output = ref<string>()
const runSource = ref<string>()
const error = ref('')
const phase = ref<'idle' | 'loading' | 'running'>('idle')
const mounted = ref(false)
const panel = ref<HTMLDetailsElement>()
let defaults: { program: string; source?: string; resources: Record<string, string> } | undefined
let pending: AbortController | undefined
let worker: Worker | undefined
let workerPreparation: Promise<void> | undefined
let timer: ReturnType<typeof setTimeout> | undefined

async function readAsset(path: string, signal: AbortSignal) {
  const url = '/book/listing-data/files/' + path.split('/').map(encodeURIComponent).join('/') + '.txt'
  const response = await fetch(withBase(url), { signal })
  if (!response.ok) throw new Error('Could not load ' + path)
  return response.text()
}

function finish() {
  clearTimeout(timer)
  phase.value = 'idle'
}

function stop() {
  pending?.abort()
  pending = undefined
  worker?.terminate()
  worker = undefined
  workerPreparation = undefined
  finish()
}

function getWorker() {
  if (worker) return worker
  const target = new Worker(new URL('./book-exercise.worker.ts', import.meta.url), { type: 'module' })
  worker = target
  target.onmessage = ({ data }) => {
    if (worker !== target) return
    if (data.startupError) {
      if (phase.value === 'running') error.value = data.startupError
      stop()
      return
    }
    if (phase.value !== 'running') return
    output.value = data.output
    error.value = data.error ?? ''
    if (engine === 'mcp') stop()
    else finish()
  }
  target.onerror = () => {
    if (worker !== target) return
    if (phase.value === 'running') {
      error.value = 'The browser could not start sxml. Try running the example again.'
    }
    stop()
  }
  return target
}

function prepareWorker(target: Worker) {
  workerPreparation ??= exerciseRuntime().then(runtime => {
    if (worker === target) {
      target.postMessage({ kind: 'warm', runtime } satisfies ExerciseMessage)
    }
  }).catch(error => {
    if (worker === target) workerPreparation = undefined
    throw error
  })
  return workerPreparation
}

async function warm() {
  if (engine === 'mcp' || worker) return
  try {
    await prepareWorker(getWorker())
  } catch {
    // The Run action can retry startup and report any failure.
  }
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
    defaults = { program: text, source: xml, resources: { ...props.config.inlineResources, ...Object.fromEntries(extra) } }
    if (file) program.value = text
    if (source) input.value = xml ?? ''
  } catch (problem) {
    if (!controller.signal.aborted) error.value = problem instanceof Error ? problem.message : String(problem)
  } finally {
    if (pending === controller) {
      pending = undefined
      finish()
    }
  }
}

async function run() {
  if (phase.value !== 'idle') return
  await prepare()
  if (!mounted.value || !defaults || phase.value !== 'idle') return
  error.value = ''
  output.value = undefined
  phase.value = 'running'
  let target: Worker | undefined
  try {
    target = getWorker()
    const job: ExerciseRun = { engine, program: program.value, method,
      variables: props.config.variables,
      module: props.config.module ? new URL(withBase(props.config.module), location.origin).href : undefined,
      source: hasInput ? input.value : undefined, resources: defaults.resources }
    runSource.value = job.source
    timer = setTimeout(() => {
      error.value = 'The run timed out. Try a smaller expression or input.'
      stop()
    }, 30_000)
    if (engine !== 'mcp') await prepareWorker(target)
    if (worker === target) {
      target.postMessage({ kind: 'run', job } satisfies ExerciseMessage)
    }
  } catch (problem) {
    if (worker !== target) return
    error.value = problem instanceof Error ? problem.message : String(problem)
    stop()
  }
}

function reset() {
  program.value = defaults?.program ?? props.config.program
  setInput(defaults?.source ?? props.config.inputXml ?? '')
}

function setInput(xml: string) {
  input.value = xml
  output.value = undefined
  error.value = ''
}

function open() {
  if (!mounted.value || !panel.value?.open) return
  if (file || source || resources.length) void prepare()
  void warm()
}
onMounted(() => {
  mounted.value = true
  open()
})
onUnmounted(() => {
  mounted.value = false
  stop()
})
</script>

<template>
  <details ref="panel" class="book-exercise vp-raw" :open="expanded || undefined" @toggle="open">
    <summary>{{ expanded && engine === 'xsd' ? 'Schema validator' : 'Try it in your browser' }} <small v-if="!expanded">{{ language }}</small></summary>
    <div class="exercise-panel">
      <div class="exercise-editors" :class="{ 'exercise-editors-expanded': expanded }">
        <label class="exercise-field">
          {{ expanded && engine === 'xsd' ? 'Schema (XSD)' : language }}
          <CodeEditor v-if="xmlProgram || engine === 'xpath'" v-model="program" :rows="programRows"
            :language="engine === 'xpath' ? 'xpath' : undefined" :disabled="phase !== 'idle'" />
          <textarea v-else v-model="program" :rows="programRows"
            wrap="soft" spellcheck="false" :disabled="phase !== 'idle'"></textarea>
        </label>
        <details v-if="hasInput" class="exercise-input" :open="expanded || undefined">
          <summary>Input XML <code v-if="source">{{ source }}</code></summary>
          <div v-if="alternateXml !== undefined" class="exercise-presets" aria-label="Input presets" role="group">
            <button type="button" :disabled="phase !== 'idle'"
              :aria-pressed="input === config.inputXml" @click="setInput(config.inputXml ?? '')">Valid XML</button>
            <button type="button" :disabled="phase !== 'idle'"
              :aria-pressed="input === alternateXml" @click="setInput(alternateXml)"
            >{{ alternateIsValid ? 'Alternate XML' : 'Invalid XML' }}</button>
          </div>
          <CodeEditor v-model="input" :rows="expanded ? programRows : 8" :disabled="phase !== 'idle'" label="Input XML" />
        </details>
      </div>
      <div class="exercise-controls">
        <button v-if="phase === 'idle'" type="button" :disabled="!mounted" @click="run">{{ expanded && engine === 'xsd' ? 'Validate XML' : 'Run ' + language }}</button>
        <button v-else type="button" @click="stop">Stop</button>
        <button type="button" :disabled="phase !== 'idle'" @click="reset">Reset</button>
        <span v-if="phase !== 'idle'" role="status">{{ phase === 'loading' ? 'Loading examples…' : 'Running…' }}</span>
      </div>
      <p v-if="error" class="exercise-error" role="alert">{{ error }}</p>
      <slot name="preview" :source="output === undefined ? input : runSource ?? ''" :output="output" />
      <slot v-if="output !== undefined && $slots.result" name="result" :output="output" />
      <div v-else-if="output !== undefined" role="status">
        <component :is="resultLabel ? 'details' : 'div'">
          <summary v-if="resultLabel">{{ resultLabel }}</summary>
          <strong v-else>Result</strong>
          <pre tabindex="0" :aria-label="resultLabel || 'Result'">{{ output || '(empty result)' }}</pre>
        </component>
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
.exercise-editors { display: grid; gap: .7rem; min-width: 0; }
.exercise-field { display: grid; gap: .35rem; min-width: 0; font-size: .85rem; font-weight: 600; }
.exercise-input { min-width: 0; }
@media (min-width: 760px) {
  .exercise-editors-expanded { grid-template-columns: minmax(0, 3fr) minmax(0, 2fr); align-items: start; }
}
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
.exercise-controls, .exercise-presets { display: flex; gap: .55rem; align-items: center; flex-wrap: wrap; font-size: .85rem; }
.exercise-presets { margin-bottom: .5rem; }
.exercise-controls button, .exercise-presets button { padding: .3rem .65rem; border: 1px solid var(--border-2); border-radius: .3rem; }
.exercise-presets button[aria-pressed="true"] { border-color: var(--accent-fg); color: var(--accent-fg); }
.exercise-controls button:first-child { background: var(--accent); color: var(--fg-on-accent); font-weight: 600; }
.exercise-controls button:disabled, .exercise-presets button:disabled { opacity: .55; }
.exercise-error { margin: 0; color: var(--vp-c-danger-1); overflow-wrap: anywhere; }
</style>
