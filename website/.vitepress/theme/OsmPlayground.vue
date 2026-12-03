<script setup lang="ts">
import { onMounted, onUnmounted, ref, shallowRef } from 'vue'
import { withBase } from 'vitepress'
import CodeEditor from './CodeEditor.vue'
import ResultMap from './ResultMap.vue'
import ResultViewer from './ResultViewer.vue'
import type { ResultView, Row } from './result-data'
import { exerciseRuntime } from './book-exercise-runtime'
import { presets } from './osm-queries'
import type { QueryResult } from './osm-playground.worker'

const program = ref<string>(presets[0].query)
const presetId = ref<string>(presets[0].id)
const description = ref<string>(presets[0].description)
const preferred = ref<ResultView>('map')
const result = shallowRef<QueryResult>()
const busy = ref(false)
const error = ref('')
let worker: Worker | undefined
let initialized = false
let disposed = false
let timeout: ReturnType<typeof setTimeout> | undefined
let dataset: Promise<string> | undefined

function readDataset() {
  dataset ??= fetch(withBase('/playground/estonia.xml')).then(response => {
    if (!response.ok) throw new Error('Could not load the Estonia extract.')
    return response.text()
  }).catch(problem => {
    dataset = undefined
    throw problem
  })
  return dataset
}

function stopWorker() {
  clearTimeout(timeout)
  worker?.terminate()
  worker = undefined
  initialized = false
  busy.value = false
}

function getWorker() {
  if (worker) return worker
  const next = new Worker(new URL('./osm-playground.worker.ts', import.meta.url), { type: 'module' })
  worker = next
  next.onmessage = ({ data }: MessageEvent<{ result?: QueryResult; error?: string; ready: boolean }>) => {
    if (worker !== next) return
    clearTimeout(timeout)
    busy.value = false
    initialized = data.ready
    error.value = data.error ?? ''
    if (data.result) result.value = data.result
  }
  next.onerror = () => {
    if (worker !== next) return
    stopWorker()
    error.value = 'The query worker stopped. Run the query again to restart it.'
  }
  return next
}

async function run() {
  if (busy.value || !program.value.trim() || disposed) return
  const next = getWorker()
  const source = program.value
  error.value = ''
  busy.value = true
  timeout = setTimeout(() => {
    if (worker !== next) return
    stopWorker()
    error.value = 'The run timed out. Try selecting fewer results and run again.'
  }, 20_000)
  try {
    if (!initialized) {
      const [runtime, xml] = await Promise.all([exerciseRuntime(), readDataset()])
      if (worker !== next) return
      next.postMessage({ runtime, xml, program: source })
      initialized = true
    } else {
      next.postMessage({ program: source })
    }
  } catch (problem) {
    if (worker !== next) return
    stopWorker()
    error.value = problem instanceof Error ? problem.message : String(problem)
  }
}

function choose(preset: typeof presets[number]) {
  if (busy.value) stopWorker()
  presetId.value = preset.id
  description.value = preset.description
  program.value = preset.query
  preferred.value = preset.view
  void run()
}

function cancel() {
  stopWorker()
  error.value = 'Query stopped.'
}

function osmLink(row: Row) {
  const id = row.osm_id
  if (typeof id !== 'string' || !/^\d+$/.test(id)) return
  return 'https://www.openstreetmap.org/' + (row.kind === 'rail' ? 'way' : 'node') + '/' + id
}

onMounted(() => { void run() })
onUnmounted(() => {
  disposed = true
  stopWorker()
})
</script>

<template>
  <section class="osm-workspace" aria-label="Estonia XQuery playground">
    <div class="presets" role="group" aria-label="Ready-to-run queries">
      <button v-for="preset in presets" :key="preset.id" type="button" :aria-pressed="presetId === preset.id"
        @click="choose(preset)">{{ preset.label }}</button>
    </div>
    <div class="osm-grid">
      <div class="query-panel">
        <div class="query-header">
          <h2>XQuery</h2>
          <a href="#xquery-primer">Syntax primer ↓</a>
        </div>
        <p>{{ description }}</p>
        <div @keydown.ctrl.enter.prevent="run" @keydown.meta.enter.prevent="run">
          <CodeEditor v-model="program" :rows="16" :disabled="false" label="Editable XQuery" language="xpath" />
        </div>
        <div class="query-controls">
          <button v-if="busy" type="button" class="run" @click="cancel">Stop</button>
          <button v-else type="button" class="run" :disabled="!program.trim()" @click="run">Run query</button>
          <span role="status">{{ busy ? 'Running…' : 'Ctrl / ⌘ + Enter' }}</span>
        </div>
        <p v-if="error" class="query-error" role="alert">{{ error }}</p>
      </div>
      <ResultViewer :result="result" :preferred="preferred">
        <template #map="{ features, selected, select }">
          <ResultMap :features="features" :selected="selected" @select="select" />
        </template>
        <template #details="{ row }">
          <a v-if="osmLink(row)" :href="osmLink(row)" target="_blank" rel="noopener noreferrer">Open in OpenStreetMap ↗</a>
        </template>
      </ResultViewer>
    </div>
  </section>
</template>

<style scoped>
.osm-workspace{margin:1.55rem 0 1.8rem}
.presets{display:flex;flex-wrap:wrap;gap:.38rem;margin-bottom:.75rem}
.presets button{border:1px solid var(--border-1);border-radius:1rem;padding:.28rem .7rem;font-size:.86rem;background:var(--surface-1)}
.presets button[aria-pressed=true],.presets button:hover{border-color:var(--accent);color:var(--accent-fg);background:var(--accent-subtle)}
.osm-grid{display:grid;grid-template-columns:minmax(0,.82fr) minmax(0,1.18fr);gap:.8rem;align-items:start}
.query-panel{min-width:0;padding:.85rem;border:1px solid var(--border-1);border-radius:.7rem;background:var(--surface-1)}
.query-header{display:flex;justify-content:space-between;align-items:baseline;gap:.45rem}
.query-header h2{margin:0;border:0;padding:0;font:650 1.05rem var(--vp-font-family-base);letter-spacing:0}
.query-header a{font-size:.83rem}
.query-panel p{margin:.45rem 0 .7rem;font-size:.88rem;line-height:1.4;color:var(--fg-2)}
.query-controls{display:flex;align-items:center;gap:.72rem;margin-top:.7rem}
.query-controls span{font-size:.77rem;color:var(--fg-2)}
.run{padding:.36rem .7rem;border-radius:.33rem;background:var(--vp-c-brand-1);color:var(--bg-app);font-weight:650}
.run:disabled{opacity:.5}.query-panel .query-error{color:var(--vp-c-danger-1);overflow-wrap:anywhere}
@media (max-width:830px){.osm-grid{grid-template-columns:minmax(0,1fr)}}
</style>
