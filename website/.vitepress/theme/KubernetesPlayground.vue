<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref, shallowRef } from 'vue'
import { withBase } from 'vitepress'
import CodeEditor from './CodeEditor.vue'
import ResultViewer from './ResultViewer.vue'
import { exerciseRuntime } from './book-exercise-runtime'
import { ciQueries } from './kubernetes-queries'
import type { Row, ViewerResult } from './result-data'
import runs from '../../playground/kubernetes-ci-runs.json'

const selected = ref('2115311265822806016')
const baseline = ref('2115301199207993344')
const preset = ref(0)
const program = ref(ciQueries[0].query)
const result = shallowRef<ViewerResult>()
const busy = ref(false)
const error = ref('')
const dirty = ref(false)
let worker: Worker | undefined
let initialized = false
let timeout: ReturnType<typeof setTimeout> | undefined
let dataset: Promise<string> | undefined

const date = new Intl.DateTimeFormat('en-GB', {
  month: 'short', day: 'numeric', hour: '2-digit', minute: '2-digit', timeZone: 'UTC',
})
const short = (run: typeof runs[number]) => date.format(new Date(run.finished))
const report = (id: string) => 'https://storage.googleapis.com/kubernetes-ci-logs/logs/ci-kubernetes-e2e-gci-gce/' + id + '/artifacts/junit_01.xml'
const prow = (id: string) => 'https://prow.k8s.io/view/gs/kubernetes-ci-logs/logs/ci-kubernetes-e2e-gci-gce/' + id
const evidence = (row: Row) => typeof row.Run === 'string' && runs.some(run => run.id === row.Run) ? report(row.Run) : undefined
const empty = computed(() => Array.isArray(result.value?.structured) && result.value.structured.length === 0)
const selectedRun = computed(() => runs.find(run => run.id === selected.value))
const baselineRun = computed(() => runs.find(run => run.id === baseline.value))

function stop() {
  clearTimeout(timeout)
  worker?.terminate()
  worker = undefined
  initialized = false
  busy.value = false
}

function stopRun() {
  stop()
  error.value = 'Query stopped.'
}

function getWorker() {
  if (worker) return worker
  const next = new Worker(new URL('./query-playground.worker.ts', import.meta.url), { type: 'module' })
  worker = next
  next.onmessage = ({ data }: MessageEvent<{ ready: boolean; result?: ViewerResult; error?: string }>) => {
    if (worker !== next) return
    clearTimeout(timeout)
    busy.value = false
    initialized = data.ready
    error.value = data.error ?? ''
    if (data.result) result.value = data.result
  }
  next.onerror = () => {
    if (worker !== next) return
    stop()
    error.value = 'The query worker stopped. Run the query again to restart it.'
  }
  return next
}

function readDataset() {
  dataset ??= fetch(withBase('/playground/kubernetes-ci.xml')).then(response => {
    if (!response.ok) throw new Error('Could not load the Kubernetes reports.')
    return response.text()
  }).catch(problem => {
    dataset = undefined
    throw problem
  })
  return dataset
}

async function run() {
  if (!program.value.trim()) return
  const next = getWorker()
  const request = {
    program: program.value,
    variables: { baseline: baseline.value, run: selected.value },
    textOutput: ciQueries[preset.value].textOutput === true,
  }
  clearTimeout(timeout)
  error.value = ''
  result.value = undefined
  dirty.value = false
  busy.value = true
  timeout = setTimeout(() => {
    if (worker !== next) return
    stop()
    error.value = 'This query took too long. Try one of the prepared queries or select a smaller result.'
  }, 20_000)
  try {
    if (initialized) next.postMessage(request)
    else {
      const [runtime, xml] = await Promise.all([exerciseRuntime(), readDataset()])
      if (worker === next) next.postMessage({ ...request, runtime, xml })
    }
  } catch (problem) {
    if (worker !== next) return
    stop()
    error.value = problem instanceof Error ? problem.message : String(problem)
  }
}

function rerun() {
  if (busy.value) stop()
  void run()
}

function choosePreset(index: number) {
  preset.value = index
  program.value = ciQueries[index].query
  rerun()
}

function chooseRun(index: number) {
  selected.value = runs[index].id
  baseline.value = runs[Math.max(index - 1, 0)].id
  rerun()
}

function edited() {
  if (busy.value) stop()
  result.value = undefined
  error.value = ''
  dirty.value = true
}

onMounted(() => { void run() })
onUnmounted(stop)
</script>

<template>
  <section class="ci-workspace" aria-label="Kubernetes CI playground">
    <div class="run-strip" aria-label="Kubernetes CI run history">
      <div class="run-heading">
        <h2>Run history</h2>
        <span>{{ runs.length }} sampled runs · UTC</span>
      </div>
      <ol class="run-list">
        <li v-for="(sample, index) in runs" :key="sample.id">
          <button type="button" class="run-card" :aria-pressed="selected === sample.id"
            :aria-label="short(sample) + (sample.failed ? ', ' + sample.failed + ' failed' : ', no failures')"
            @click="chooseRun(index)">
            <time :datetime="sample.finished">{{ short(sample) }}</time>
            <span :class="{ failed: sample.failed }">{{ sample.failed ? sample.failed + ' failed' : 'No failures' }}</span>
          </button>
        </li>
      </ol>
      <div class="baseline">
        <label for="ci-baseline">Baseline</label>
        <select id="ci-baseline" v-model="baseline" @change="rerun">
          <option v-for="sample in runs" :key="sample.id" :value="sample.id">{{ short(sample) }} · {{ sample.failed ? 'failed' : 'passed' }}</option>
        </select>
        <div class="report-links">
          <a v-if="baselineRun" :href="report(baselineRun.id)">Baseline XML</a>
          <a v-if="selectedRun" :href="report(selectedRun.id)">Selected XML</a>
          <a v-if="selectedRun" :href="prow(selectedRun.id)">View run in Prow</a>
        </div>
      </div>
    </div>

    <div class="ci-presets" role="group" aria-label="CI query examples">
      <button v-for="(item, index) in ciQueries" :key="item.label" type="button" :aria-pressed="preset === index"
        @click="choosePreset(index)">{{ item.label }}</button>
    </div>
    <div class="ci-grid">
      <div class="ci-editor">
        <h2>XQuery</h2>
        <p>{{ ciQueries[preset].description }}</p>
        <div @keydown.ctrl.enter.prevent="rerun" @keydown.meta.enter.prevent="rerun">
          <CodeEditor :model-value="program" :rows="17" :disabled="false" label="Editable CI query" language="xpath"
            @update:model-value="program = $event; edited()" />
        </div>
        <div class="ci-controls">
          <button v-if="busy" type="button" class="primary" @click="stopRun">Stop</button>
          <button v-else type="button" class="primary" :disabled="!program.trim()" @click="run">Run query</button>
          <span>Ctrl / ⌘ + Enter</span>
        </div>
        <p v-if="error" class="failed" role="alert">{{ error }}</p>
      </div>
      <div class="ci-output">
        <p v-if="busy" class="ci-state" role="status">Running query…</p>
        <p v-else-if="dirty" class="ci-state" role="status">Run your edited query to see its results.</p>
        <p v-else-if="empty" class="ci-state" role="status">No rows matched for these runs.</p>
        <ResultViewer v-else-if="result" :result="result"
          :preferred="ciQueries[preset].view ?? (result.documents?.length ? 'source' : 'table')" :title="ciQueries[preset].label">
          <template #details="{ row }">
            <div v-if="evidence(row)">
              <dt>Evidence</dt>
              <dd><a :href="evidence(row)">Open the original JUnit report</a></dd>
            </div>
          </template>
        </ResultViewer>
      </div>
    </div>
  </section>
</template>

<style scoped>
.ci-workspace { margin: 1.4rem 0 2rem; }
.run-strip, .ci-editor, .ci-state { padding: .85rem; border: 1px solid var(--border-1); background: var(--surface-1); }
.run-heading, .baseline, .report-links, .ci-controls, .ci-presets { display: flex; flex-wrap: wrap; align-items: center; gap: .5rem .75rem; }
.run-heading { justify-content: space-between; }
.run-heading h2, .ci-editor h2 { margin: 0; padding: 0; border: 0; font: 650 1.05rem var(--vp-font-family-base); letter-spacing: 0; }
.run-heading span, .baseline, .ci-state { font-size: .85rem; }
.ci-workspace .run-list { display: grid; grid-template-columns: repeat(auto-fit, minmax(6.6rem, 1fr)); gap: .45rem; margin: .55rem 0 .7rem; padding: .12rem; list-style: none; }
.ci-workspace .run-list li { min-width: 0; margin: 0; }
.run-card, .ci-presets button { padding: .32rem .62rem; border: 1px solid var(--border-1); background: var(--surface-1); font-size: .84rem; }
.run-card { display: grid; text-align: left; width: 100%; }
.run-card time { white-space: nowrap; }
.run-card span { font-size: .74rem; }
.run-card[aria-pressed="true"], .ci-presets button[aria-pressed="true"] { border-color: var(--accent); color: var(--accent-fg); background: var(--accent-subtle); }
.baseline select { max-width: 100%; padding: .2rem .38rem; border: 1px solid var(--border-1); color: var(--fg-1); background: var(--bg-app); }
.report-links { margin-inline-start: auto; }
.ci-presets { margin: .85rem 0; }
.ci-grid { display: grid; grid-template-columns: minmax(0, .9fr) minmax(0, 1.1fr); align-items: start; gap: .8rem; }
.ci-output { min-width: 0; }
.ci-editor p { margin: .45rem 0 .7rem; font-size: .87rem; line-height: 1.45; }
.ci-controls { margin-top: .55rem; }
.ci-controls span { font-size: .77rem; color: var(--fg-2); }
.primary { padding: .3rem .66rem; color: var(--bg-app); background: var(--vp-c-brand-1); font-weight: 650; }
.primary:disabled { opacity: .5; }
.failed, .ci-editor .failed { color: var(--vp-c-danger-1); }
.ci-output .ci-state { margin: 0; }
@media (max-width: 820px) {
  .ci-grid { grid-template-columns: minmax(0, 1fr); }
  .ci-output { grid-row: 1; }
  .report-links { margin-inline-start: 0; }
}
</style>
