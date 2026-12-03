<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { displayValue, resultRows, type ResultView } from './result-data'
import type { QueryResult } from './osm-playground.worker'

const props = defineProps<{ result?: QueryResult; preferred: ResultView }>()
const slots = defineSlots<{
  map?(properties: { features: typeof features.value; selected?: number; select: (index: number) => void }): unknown
  details?(properties: { row: NonNullable<typeof selection.value> }): unknown
}>()
const modes = [{ id: 'map', name: 'Map' }, { id: 'table', name: 'Table' }, { id: 'raw', name: 'Raw' }] as const
const view = ref<ResultView>('map')
const selected = ref<number>()
const page = ref(0)
const copied = ref(false)
const pageSize = 35

const rows = computed(() => resultRows(props.result?.structured))
const geographic = computed(() => rows.value.some(entry => entry.shapes.length > 0))
const mapAvailable = computed(() => !!slots.map && (!props.result || geographic.value))
const columns = computed(() => [...new Set(rows.value.flatMap(entry => Object.keys(entry.row)))])
const pageRows = computed(() => rows.value.slice(page.value * pageSize, (page.value + 1) * pageSize))
const pageCount = computed(() => Math.ceil(rows.value.length / pageSize))
const features = computed(() => rows.value.map(entry => ({
  label: displayValue(entry.row.name ?? entry.row.label ?? entry.row.kind ?? 'Query result'),
  shapes: entry.shapes,
})))
const selection = computed(() => selected.value === undefined ? undefined : rows.value[selected.value]?.row)

watch(() => props.result, result => {
  selected.value = undefined
  page.value = 0
  copied.value = false
  view.value = props.preferred === 'map' && mapAvailable.value
    ? 'map' : props.preferred !== 'raw' && rows.value.length > 0 ? 'table' : 'raw'
}, { immediate: true })

function choose(index: number) {
  selected.value = index
  page.value = Math.floor(index / pageSize)
}
async function copy() {
  if (!props.result) return
  try {
    await navigator.clipboard.writeText(props.result.raw)
    copied.value = true
  } catch {
    copied.value = false
  }
}
</script>

<template>
  <section class="results" aria-labelledby="results-title">
    <div class="result-head">
      <div>
        <h2 id="results-title">Result</h2>
        <span v-if="result && rows.length">{{ rows.length.toLocaleString() }} {{ geographic ? 'features' : 'rows' }}</span>
      </div>
      <div class="modes" aria-label="Result views">
        <button v-for="mode in modes" :key="mode.id" type="button" :aria-pressed="view === mode.id"
          :disabled="mode.id === 'table' ? !rows.length : mode.id === 'raw' ? !result : !mapAvailable"
          @click="view = mode.id">{{ mode.name }}</button>
      </div>
    </div>

    <slot v-if="view === 'map'" name="map" :features="features" :selected="selected" :select="choose" />
    <div v-else-if="view === 'table'" class="tabular">
      <div class="table-scroll">
        <table>
          <thead><tr><th v-for="column in columns" :key="column" scope="col">{{ column }}</th></tr></thead>
          <tbody>
            <tr v-for="(entry, index) in pageRows" :key="index"
              :class="{ 'selected-row': selected === page * pageSize + index }">
              <td v-for="(column, columnIndex) in columns" :key="column">
                <button v-if="columnIndex === 0" type="button" @click="choose(page * pageSize + index)">
                  {{ displayValue(entry.row[column]) }}
                </button>
                <template v-else>{{ displayValue(entry.row[column]) }}</template>
              </td>
            </tr>
          </tbody>
        </table>
      </div>
      <div v-if="pageCount > 1" class="pagination">
        <button type="button" :disabled="page === 0" @click="page--">Previous</button>
        <span>{{ page + 1 }} of {{ pageCount }}</span>
        <button type="button" :disabled="page + 1 >= pageCount" @click="page++">Next</button>
      </div>
    </div>
    <div v-else-if="result" class="raw">
      <button type="button" class="copy" @click="copy">{{ copied ? 'Copied' : 'Copy result' }}</button>
      <p v-if="result.truncated">Showing the first 1.5 million characters.</p>
      <pre><code>{{ result.raw || '(empty result)' }}</code></pre>
    </div>

    <dl v-if="selection" class="selection" aria-label="Selected result">
      <div v-for="(value, key) in selection" :key="key"><dt>{{ key }}</dt><dd>{{ displayValue(value) }}</dd></div>
      <slot name="details" :row="selection" />
    </dl>
  </section>
</template>

<style scoped>
.results{min-width:0;background:var(--surface-1);border:1px solid var(--border-1);border-radius:.7rem;overflow:hidden}
.result-head{display:flex;justify-content:space-between;align-items:center;gap:.45rem;padding:.7rem .88rem;border-bottom:1px solid var(--border-1)}
.result-head>div:first-child{display:flex;align-items:baseline;gap:.55rem;flex-wrap:wrap}
.result-head h2{margin:0;border:0;padding:0;font:650 1.05rem var(--vp-font-family-base);letter-spacing:0}
.result-head span{font-size:.77rem;color:var(--fg-2)}
.modes{display:flex;gap:.12rem}.modes button,.pagination button,.copy{border:1px solid var(--border-1);border-radius:.35rem;padding:.27rem .5rem;font-size:.81rem}
.modes button[aria-pressed=true]{color:var(--accent-fg);background:var(--accent-subtle);border-color:var(--accent)}
button:disabled{opacity:.42;cursor:default}
.raw{padding:.75rem}.raw p{font-size:.8rem;margin:.5rem 0}.raw pre{max-height:30rem;overflow:auto;white-space:pre-wrap;overflow-wrap:anywhere;font-size:.78rem}
.table-scroll{max-height:30rem;overflow:auto}
.tabular table{display:table;margin:0;width:100%;font-size:.84rem;min-width:max-content;border-collapse:collapse}
.tabular td,.tabular th{border-width:0 0 1px;padding:.44rem .68rem;text-align:left;max-width:22rem;overflow-wrap:anywhere}
.tabular th{position:sticky;top:0;background:var(--surface-2);color:var(--fg-1)}
.tabular button{color:var(--accent-fg);text-align:left;text-decoration:underline;text-underline-offset:.2em}
.selected-row{outline:2px solid var(--accent);outline-offset:-2px}
.pagination,.selection{display:flex;gap:.6rem;align-items:center;flex-wrap:wrap;padding:.65rem .85rem;font-size:.81rem}
.selection{margin:0;border-top:1px solid var(--border-1)}
.selection div{min-width:0}.selection dt{font-size:.72rem;color:var(--fg-2)}.selection dd{margin:0;overflow-wrap:anywhere}
.selection a{color:var(--accent-fg)}
</style>
