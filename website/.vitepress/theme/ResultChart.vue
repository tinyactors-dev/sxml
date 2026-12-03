<script setup lang="ts">
import { computed, ref } from 'vue'
import type { Plot } from './result-data'

const props = defineProps<{ plot: Plot; selected?: number }>()
const emit = defineEmits<{ select: [index: number] }>()
const lines = ref(false)
const number = new Intl.NumberFormat(undefined, { maximumSignificantDigits: 5 })
const extent = (values: number[], includeZero = false) => {
  const min = Math.min(...values, ...(includeZero ? [0] : []))
  const max = Math.max(...values, ...(includeZero ? [0] : []))
  const scale = Math.max(Math.abs(min), Math.abs(max)) || 1
  return { min, max, fraction: (value: number) => min === max ? .5 :
    (value / scale - min / scale) / (max / scale - min / scale) }
}
const x = computed(() => extent(props.plot.points.map(point => point.x)))
const y = computed(() => extent(props.plot.points.map(point => point.y), props.plot.kind === 'bars'))
const marks = computed(() => props.plot.points.map(point => ({ ...point,
  cx: 66 + x.value.fraction(point.x) * 462, cy: 205 - y.value.fraction(point.y) * 174,
})))
const trace = computed(() => [...marks.value].sort((a, b) => a.x - b.x).map(point => `${point.cx},${point.cy}`).join(' '))
const zero = computed(() => y.value.fraction(0))
</script>

<template>
  <div v-if="plot.kind === 'bars'" class="bars" aria-label="Bar chart">
    <button v-for="point in plot.points" :key="point.index" type="button" class="bar-row"
      :aria-pressed="selected === point.index" @click="emit('select', point.index)">
      <span>{{ point.label }}</span>
      <span class="track" aria-hidden="true">
        <span class="bar" :style="{ left: Math.min(zero, y.fraction(point.y)) * 100 + '%', width: Math.abs(y.fraction(point.y) - zero) * 100 + '%' }" />
        <span class="zero" :style="{ left: zero * 100 + '%' }" />
      </span>
      <strong>{{ number.format(point.y) }}</strong>
    </button>
  </div>
  <div v-else class="plot">
    <div class="plot-controls" role="group" aria-label="Chart style">
      <button type="button" :aria-pressed="!lines" @click="lines = false">Scatter</button>
      <button type="button" :aria-pressed="lines" @click="lines = true">Line</button>
    </div>
    <svg viewBox="0 0 550 248" role="group" :aria-label="lines ? 'Line chart' : 'Scatter chart'">
      <g class="axes" aria-hidden="true">
        <path d="M66 31V205H528M66 31H528" />
        <text x="60" y="36" text-anchor="end">{{ number.format(y.max) }}</text>
        <text v-if="y.min !== y.max" x="60" y="210" text-anchor="end">{{ number.format(y.min) }}</text>
        <text x="66" y="227">{{ number.format(x.min) }}</text>
        <text v-if="x.min !== x.max" x="528" y="227" text-anchor="end">{{ number.format(x.max) }}</text>
        <text x="295" y="240" text-anchor="middle">x</text>
        <text x="18" y="120" text-anchor="middle">y</text>
      </g>
      <polyline v-if="lines" :points="trace" class="trace" />
      <circle v-for="point in marks" :key="point.index" :cx="point.cx" :cy="point.cy" r="6" tabindex="0" role="button"
        :aria-label="`${point.label}, x ${point.x}, y ${point.y}`" :aria-pressed="selected === point.index"
        @click="emit('select', point.index)" @keydown.enter="emit('select', point.index)" @keydown.space.prevent="emit('select', point.index)">
        <title>{{ point.label }} · {{ number.format(point.y) }}</title>
      </circle>
    </svg>
  </div>
</template>

<style scoped>
.bars{max-height:28rem;overflow:auto;padding:.45rem .8rem}
.bar-row{display:grid;grid-template-columns:minmax(5rem,1fr) minmax(3rem,2fr) auto;gap:.55rem;width:100%;text-align:left;align-items:center;font-size:.81rem;padding:.38rem 0}
.bar-row>span:first-child{overflow-wrap:anywhere}.bar-row strong{font-variant-numeric:tabular-nums}
.track{position:relative;background:var(--surface-2);height:.7rem}.bar,.zero{position:absolute;height:100%}.bar{background:var(--accent);border-radius:.15rem}.zero{width:1px;background:var(--fg-2)}
.plot-controls{display:flex;justify-content:flex-end;gap:.25rem;padding:.6rem .65rem 0}.plot-controls button{border:1px solid var(--border-1);border-radius:.3rem;padding:.2rem .55rem;font-size:.8rem}
.plot-controls [aria-pressed=true],.bar-row[aria-pressed=true]{color:var(--accent-fg);background:var(--accent-subtle)}
svg{display:block;width:100%;height:auto}.axes path,.trace{stroke:var(--border-2);fill:none}.axes text{fill:var(--fg-2);font:13px var(--vp-font-family-base)}.trace{stroke:var(--accent);stroke-width:2}
circle{fill:var(--accent);stroke:var(--surface-1);stroke-width:1.75;cursor:pointer}circle:is(:focus-visible,[aria-pressed=true]){stroke:var(--fg-1);stroke-width:3}
</style>
