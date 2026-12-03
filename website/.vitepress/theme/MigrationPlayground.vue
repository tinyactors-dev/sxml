<script setup lang="ts">
import { computed, nextTick, onUnmounted, ref, shallowRef } from 'vue'
import CodeEditor from './CodeEditor.vue'
import ResultViewer from './ResultViewer.vue'
import { exerciseRuntime } from './book-exercise-runtime'
import { migrationFixtures } from './migration-fixtures'
import type { Candidate, MigrationResult } from './migration-engine'
import type { SourceSpan, ViewerResult } from './result-data'
import rule from './migration-plan.xq?raw'

const steps = [
  { id: 'source', label: 'Source' },
  { id: 'tree', label: 'Syntax tree' },
  { id: 'plan', label: 'Change plan' },
  { id: 'diff', label: 'Diff' },
] as const
type Step = typeof steps[number]['id']

const files = ref(migrationFixtures.map(file => ({ name: file.name, source: file.source })))
const current = ref(0)
const step = ref<Step>('source')
const result = shallowRef<MigrationResult[]>()
const selected = shallowRef<Candidate>()
const editor = ref<InstanceType<typeof CodeEditor>>()
const busy = ref(false)
const error = ref('')
const dirty = computed(() => result.value?.some((file, index) => files.value[index].source !== file.source))
const defaults = computed(() => files.value.every((file, index) => file.source === migrationFixtures[index].source))
const analysis = computed(() => dirty.value ? undefined : result.value?.[current.value])
const candidate = computed(() => selected.value ?? analysis.value?.candidates[0])
const total = computed(() => result.value?.reduce((count, file) => count + file.edits, 0) ?? 0)
const examples = computed(() => !dirty.value && defaults.value && result.value?.map((file, index) => ({
  name: file.name,
  passed: file.edits === migrationFixtures[index].replacements &&
    migrationFixtures[index].expected.every(line => file.updated.includes(line)),
})))
const source = computed({
  get: () => files.value[current.value].source,
  set: (value: string) => {
    files.value[current.value].source = value
    selected.value = undefined
    step.value = 'source'
  },
})

let worker: Worker | undefined
let timer: ReturnType<typeof setTimeout> | undefined
let receivedRuntime = false

function stop() {
  clearTimeout(timer)
  worker?.terminate()
  worker = undefined
  receivedRuntime = false
  busy.value = false
}

async function run() {
  if (busy.value) return
  if (files.value.some(file => file.source.length > 12_000)) {
    error.value = 'Use at most 12,000 characters per file in this example.'
    return
  }
  selected.value = undefined
  result.value = undefined
  error.value = ''
  busy.value = true
  const next = worker ?? new Worker(new URL('./migration.worker.ts', import.meta.url), { type: 'module' })
  worker = next
  const snapshot = files.value.map(file => ({ ...file }))
  next.onmessage = ({ data }: MessageEvent<{ result?: MigrationResult[]; error?: string }>) => {
    if (worker !== next) return
    clearTimeout(timer)
    busy.value = false
    result.value = data.result
    error.value = data.error ?? ''
    if (data.result) {
      receivedRuntime = true
      if (step.value === 'source') step.value = 'plan'
    } else {
      stop()
    }
  }
  next.onerror = () => {
    if (worker !== next) return
    stop()
    error.value = 'The migration worker stopped. Run it again to restart it.'
  }
  timer = setTimeout(() => {
    if (worker !== next) return
    stop()
    error.value = 'The analysis timed out. Try running it again.'
  }, 30_000)
  try {
    const wasm = receivedRuntime ? undefined : (await exerciseRuntime()).wasm
    if (worker === next) next.postMessage({ wasm, files: snapshot })
  } catch (problem) {
    if (worker !== next) return
    stop()
    error.value = problem instanceof Error ? problem.message : String(problem)
  }
}

function chooseFile(index: number) {
  current.value = index
  selected.value = undefined
}

async function inspect(entry: Candidate) {
  selected.value = entry
  if (entry.start === null || entry.start === undefined || entry.end === null || entry.end === undefined) return
  await nextTick()
  editor.value?.selectSpan(entry.start, entry.end)
}

function reset() {
  stop()
  files.value = migrationFixtures.map(file => ({ name: file.name, source: file.source }))
  result.value = undefined
  selected.value = undefined
  error.value = ''
  current.value = 0
  step.value = 'source'
}

function showAnnotation(id: string) {
  const match = analysis.value?.candidates.find(entry => entry.line + ':' + entry.column === id)
  if (match) void inspect(match)
}

function xmlHighlight(xml: string, entry: Candidate | undefined, element: string): SourceSpan | undefined {
  if (!entry) return
  // Source positions are attached to the property in the tree and copied to the plan.
  const needle = 'line="' + entry.line + '" column="' + entry.column + '"'
  const start = xml.indexOf('<' + element + ' ' + needle)
  return start < 0 ? undefined : { start, end: xml.indexOf('>', start) + 1 }
}

const presentation = computed<ViewerResult | undefined>(() => {
  const file = analysis.value
  if (step.value === 'source') {
    return { raw: source.value, documents: [{ name: files.value[current.value].name, text: source.value, language: 'typescript' }] }
  }
  if (!file) return
  if (step.value === 'tree') {
    return { raw: file.tree, documents: [{
      name: file.name + ' · syntax tree', text: file.tree, language: 'xml',
      highlight: xmlHighlight(file.tree, candidate.value, 'property_identifier field="property"'),
      annotations: file.candidates.flatMap(entry => {
        const span = xmlHighlight(file.tree, entry, 'property_identifier field="property"')
        return span ? [{ id: entry.line + ':' + entry.column, offset: span.start, label: 'Show ' + entry.callee + ' at source line ' + entry.line }] : []
      }),
    }] }
  }
  if (step.value === 'plan') {
    return { raw: file.plan, documents: [
      { name: 'Change plan (XML)', text: file.plan, language: 'xml', highlight: xmlHighlight(file.plan, candidate.value, 'candidate') },
      { name: 'Selection rule (XQuery)', text: rule, language: 'xquery' },
    ] }
  }
  const diff = file.diff || 'No changes in ' + file.name + '.'
  return { raw: diff, documents: [
    { name: 'Patch', text: diff, language: 'diff' },
    { name: file.name + ' · proposed', text: file.updated, language: 'typescript' },
  ] }
})

onUnmounted(stop)
</script>

<template>
  <section class="migration" aria-label="TypeScript migration playground">
    <div class="workspace-bar">
      <div class="files" role="group" aria-label="Project files">
        <button v-for="(file, index) in files" :key="file.name" type="button" :aria-pressed="current === index"
          @click="chooseFile(index)">{{ file.name }}</button>
      </div>
      <div class="actions">
        <button v-if="busy" type="button" class="run" @click="stop">Stop</button>
        <button v-else type="button" class="run" @click="run">Run migration</button>
        <button type="button" @click="reset">Reset</button>
      </div>
    </div>

    <p class="status" role="status">
      <template v-if="busy">Analyzing project…</template>
      <template v-else-if="dirty">Source changed. Run again to review the new plan.</template>
      <template v-else-if="result">{{ total }} proposed {{ total === 1 ? 'edit' : 'edits' }} across {{ result.filter(file => file.edits).length }} files</template>
      <template v-else>Run the migration to see which calls would change.</template>
    </p>
    <p v-if="error" class="error" role="alert">{{ error }}</p>

    <div class="steps" role="group" aria-label="Migration stages">
      <button v-for="phase in steps" :key="phase.id" type="button" :aria-pressed="step === phase.id"
        :disabled="phase.id !== 'source' && !analysis" @click="step = phase.id">{{ phase.label }}</button>
    </div>

    <div class="migration-grid">
      <div class="edit-panel">
        <h2>{{ files[current].name }}</h2>
        <div @keydown.ctrl.enter.prevent="run" @keydown.meta.enter.prevent="run">
          <CodeEditor ref="editor" v-model="source" :rows="13" :disabled="busy" :label="'Edit ' + files[current].name"
            language="typescript" />
        </div>

        <div v-if="analysis?.candidates.length" class="evidence">
          <h3>Call sites</h3>
          <div class="call-sites" role="group" aria-label="Call sites">
            <button v-for="entry in analysis.candidates" :key="entry.line + ':' + entry.column" type="button"
              :aria-pressed="candidate === entry" @click="inspect(entry)">
              <code>{{ entry.callee }}</code>
              <span>Line {{ entry.line }} · {{ entry.action === 'rename' ? 'Rename' : 'Keep' }}</span>
            </button>
          </div>
          <div v-if="candidate" class="explanation" aria-live="polite">
            <strong>Why this {{ candidate.action === 'rename' ? 'matched' : 'stays' }}</strong>
            <p>{{ candidate.evidence }}</p>
          </div>
        </div>
        <p v-else-if="analysis" class="status">No direct <code>.track()</code> calls in this file.</p>
      </div>

      <div class="inspection">
        <ResultViewer v-if="presentation" :key="step + current" :result="presentation" preferred="source"
          :title="steps.find(phase => phase.id === step)?.label" @annotation="showAnnotation" />
      </div>
    </div>

    <div v-if="examples" class="checks">
      <h2>Example checks</h2>
      <ul>
        <li v-for="example in examples" :key="example.name">
          <code>{{ example.name }}</code>
          <span :class="{ failed: !example.passed }">{{ example.passed ? 'Passed' : 'Failed' }}</span>
        </li>
      </ul>
    </div>
  </section>
</template>

<style scoped>
.migration { margin: 1.65rem 0 2.2rem; }
.workspace-bar, .files, .actions, .steps { display: flex; flex-wrap: wrap; gap: .38rem; align-items: center; }
.workspace-bar { justify-content: space-between; gap: .6rem; }
.files button, .actions button, .steps button, .call-sites button {
  min-height: 34px; border: 1px solid var(--border-1); border-radius: 2px; padding: .3rem .6rem;
  font-size: .83rem; background: var(--surface-1);
}
.files button { font-family: var(--vp-font-family-mono); }
.migration button:hover:not(:disabled) { border-color: var(--accent); }
.migration button:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
.migration button[aria-pressed="true"] { border-color: var(--accent); background: var(--accent-subtle); color: var(--accent-fg); }
.actions .run { background: var(--vp-c-brand-1); color: var(--bg-app); font-weight: 650; }
.steps button:disabled { opacity: .48; }
.migration-grid { display: grid; grid-template-columns: minmax(0, .9fr) minmax(0, 1.1fr); gap: .85rem; align-items: start; }
.edit-panel, .checks { min-width: 0; padding: .8rem; border: 1px solid var(--border-1); background: var(--surface-1); }
.edit-panel h2, .checks h2, .evidence h3 { margin: 0 0 .6rem; padding: 0; border: 0; font: 650 .94rem var(--vp-font-family-base); letter-spacing: 0; }
.inspection { min-width: 0; }
.steps { margin-bottom: .5rem; }
.migration :is(.status, .error) { margin: .55rem 0; font-size: .85rem; }
.status { color: var(--fg-2); }
.error, .failed { color: var(--vp-c-danger-1); }
.evidence { margin-top: .8rem; }
.call-sites { display: grid; gap: .32rem; }
.call-sites button { display: flex; flex-wrap: wrap; align-items: baseline; justify-content: space-between; text-align: left; gap: .4rem; }
.call-sites button > span { color: var(--fg-2); font-size: .77rem; }
.explanation { margin-top: .6rem; padding: .55rem .65rem; border-left: 2px solid var(--accent); font-size: .86rem; background: var(--surface-2); }
.migration .explanation p { margin: .15rem 0 0; line-height: 1.48; }
.checks { margin-top: .85rem; }
.migration .checks ul { margin: 0; padding: 0; list-style: none; display: flex; flex-wrap: wrap; gap: .45rem .8rem; }
.migration .checks li { margin: 0; font-size: .82rem; }
.checks li > span { margin-inline-start: .4rem; }
@media (max-width: 780px) {
  .migration-grid { grid-template-columns: minmax(0, 1fr); }
  .edit-panel :deep(textarea) { max-height: 12rem; }
}
</style>
