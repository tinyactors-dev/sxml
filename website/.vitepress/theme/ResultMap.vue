<script setup lang="ts">
import { computed, onMounted, ref, watch } from 'vue'
import { withBase } from 'vitepress'
import { shapesFor, type Coordinate, type Shape } from './result-data'

const props = defineProps<{ features: { label: string; shapes: Shape[] }[]; selected?: number; context?: 'estonia' }>()
const emit = defineEmits<{ select: [index: number] }>()
const bounds = { minX: 0, minY: 0, width: 800, height: 510 }
const initial = () => ({ x: 400, y: 255, scale: 1 })
const camera = ref(initial())
const active = ref<number>()
const base = ref<{ name: string; paths: string[] }[]>([])
let drag: { id: number; left: number; top: number; x: number; y: number; moved: boolean } | undefined
const windowBox = computed(() => {
  const { x, y, scale } = camera.value
  return [x - 400 / scale, y - 255 / scale, 800 / scale, 510 / scale].join(' ')
})

const range = computed(() => {
  let west = 180, east = -180, south = 90, north = -90
  for (const { shapes } of props.features) for (const shape of shapes) {
    const points = shape.kind === 'point' ? [shape.point] : shape.kind === 'line' ? shape.points : shape.rings.flat()
    for (const [longitude, latitude] of points) {
      west = Math.min(west, longitude)
      east = Math.max(east, longitude)
      south = Math.min(south, latitude)
      north = Math.max(north, latitude)
    }
  }
  return west > east ? undefined : { west, east, south, north }
})
const estonia = computed(() => {
  const r = range.value
  return props.context === 'estonia' && (!r || (r.west >= 21.7 && r.east <= 28.9 && r.south >= 57.55 && r.north <= 59.9))
})
const projection = computed(() => {
  const r = range.value
  if (estonia.value) return { lon: 25.3, lat: 58.73, dx: 106, dy: 204 }
  if (!r) return { lon: 0, lat: 0, dx: 2, dy: 2 }
  const lon = (r.west + r.east) / 2
  const lat = (r.south + r.north) / 2
  const aspect = Math.max(.15, Math.cos(lat * Math.PI / 180))
  const dy = Math.min(700 / Math.max(.05, (r.east - r.west) * aspect), 420 / Math.max(.05, r.north - r.south))
  return { lon, lat, dx: dy * aspect, dy }
})
watch(projection, (next, previous) => {
  if (next.lon !== previous.lon || next.lat !== previous.lat || next.dx !== previous.dx || next.dy !== previous.dy) {
    camera.value = initial()
    active.value = undefined
  }
})

function project([longitude, latitude]: Coordinate, frame = projection.value): Coordinate {
  return [400 + (longitude - frame.lon) * frame.dx, 255 - (latitude - frame.lat) * frame.dy]
}

function path(points: Coordinate[], close = false, frame = projection.value) {
  return points.map((point, index) => {
    const [x, y] = project(point, frame)
    return (index ? 'L' : 'M') + x.toFixed(2) + ',' + y.toFixed(2)
  }).join('') + (close ? 'Z' : '')
}

function trace(shape: Shape, frame = projection.value) {
  return shape.kind === 'polygon' ? shape.rings.map(ring => path(ring, true, frame)).join('')
    : shape.kind === 'line' ? path(shape.points, false, frame) : ''
}

const marks = computed(() => props.features.flatMap((feature, index) =>
  feature.shapes.map(shape => ({
    index, label: feature.label, kind: shape.kind,
    point: shape.kind === 'point' ? project(shape.point) : undefined, path: trace(shape),
  })),
))
const estoniaFrame = { lon: 25.3, lat: 58.73, dx: 106, dy: 204 }
const cities = [
  { name: 'Tallinn', coordinates: [24.75, 59.44] },
  { name: 'Tartu', coordinates: [26.72, 58.38] },
  { name: 'Pärnu', coordinates: [24.50, 58.39] },
  { name: 'Narva', coordinates: [28.19, 59.38] },
  { name: 'Saaremaa', coordinates: [22.45, 58.48] },
].map(city => ({ ...city, xy: project(city.coordinates as Coordinate, estoniaFrame) }))
const meridians = [22, 24, 26, 28].map(degree => ({
  degree, x: project([degree, 58], estoniaFrame)[0],
}))
const parallels = [58, 59].map(degree => ({ degree, y: project([24, degree], estoniaFrame)[1] }))

onMounted(async () => {
  if (props.context !== 'estonia') return
  try {
    const response = await fetch(withBase('/playground/boundaries.json'))
    if (!response.ok) return
    const countries = await response.json() as { name: string; geometry: unknown }[]
    base.value = countries.map(country => ({ name: country.name, paths: shapesFor(country.geometry).map(shape => trace(shape, estoniaFrame)) }))
  } catch {
    // The points and coordinate grid work without the background layer.
  }
})

function zoom(factor: number) {
  camera.value.scale = Math.min(7, Math.max(1, camera.value.scale * factor))
  if (camera.value.scale === 1) camera.value = initial()
}

function start(event: PointerEvent) {
  if (event.button !== 0 || camera.value.scale <= 1) return
  drag = { id: event.pointerId, left: event.clientX, top: event.clientY,
    x: camera.value.x, y: camera.value.y, moved: false }
}

function move(event: PointerEvent) {
  if (!drag || drag.id !== event.pointerId) return
  const dx = event.clientX - drag.left
  const dy = event.clientY - drag.top
  if (!drag.moved && Math.abs(dx) + Math.abs(dy) < 6) return
  drag.moved = true
  const surface = event.currentTarget as SVGSVGElement
  surface.setPointerCapture(event.pointerId)
  const factor = bounds.width / surface.getBoundingClientRect().width / camera.value.scale
  camera.value.x = Math.min(800, Math.max(0, drag.x - dx * factor))
  camera.value.y = Math.min(510, Math.max(0, drag.y - dy * factor))
}

function end() {
  if (drag?.moved) window.setTimeout(() => { drag = undefined }, 0)
  else drag = undefined
}
function panByKey(event: KeyboardEvent) {
  const directions: Record<string, Coordinate> = {
    ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1],
  }
  const direction = directions[event.key]
  if (!direction || camera.value.scale <= 1) return
  event.preventDefault()
  camera.value.x = Math.min(800, Math.max(0, camera.value.x + direction[0] * 60 / camera.value.scale))
  camera.value.y = Math.min(510, Math.max(0, camera.value.y + direction[1] * 60 / camera.value.scale))
}
function select(index: number) {
  if (!drag?.moved) emit('select', index)
}
</script>

<template>
  <div class="result-map">
    <svg :viewBox="windowBox" class="map" role="group" tabindex="0"
      :aria-label="`${estonia ? 'Map of Estonia' : 'Coordinate map'} showing query results. After zooming in, use arrow keys to pan.`"
      :class="{ zoomed: camera.scale > 1 }" @pointerdown="start" @pointermove="move"
      @pointerup="end" @pointercancel="end" @pointerleave="end" @keydown="panByKey">
      <g v-if="estonia" aria-hidden="true">
        <g v-for="country in base" :key="country.name">
          <path v-for="(border, index) in country.paths" :key="index" :d="border"
            :class="['country', { estonia: country.name === 'Estonia' }]" fill-rule="evenodd" vector-effect="non-scaling-stroke" />
        </g>
        <g v-for="line in meridians" :key="line.degree">
          <line :x1="line.x" :x2="line.x" y1="0" y2="510" />
          <text :x="line.x + 5" y="498" class="degree">{{ line.degree }}° E</text>
        </g>
        <g v-for="line in parallels" :key="line.degree">
          <line x1="0" x2="800" :y1="line.y" :y2="line.y" />
          <text x="9" :y="line.y - 5" class="degree">{{ line.degree }}° N</text>
        </g>
        <text x="425" y="64" class="water-label">Gulf of Finland</text>
        <text x="86" y="270" class="water-label">Baltic Sea</text>
        <text v-for="city in cities" :key="city.name" :x="city.xy[0]+8" :y="city.xy[1]-8"
          class="city-label">{{ city.name }}</text>
      </g>
      <g v-else aria-hidden="true">
        <rect x="50" y="45" width="700" height="420" fill="none" class="grid" />
        <path d="M225 45v420m175-420v420m175-420v420M50 150h700M50 255h700M50 360h700" class="grid" />
        <text x="400" y="489" class="degree" text-anchor="middle">Center {{ projection.lat.toFixed(2) }}°, {{ projection.lon.toFixed(2) }}°</text>
      </g>
      <g v-for="(mark, index) in marks" :key="index" class="mark"
        :class="{ picked: selected === mark.index || active === mark.index }" :aria-label="mark.label" role="button" tabindex="0"
        @pointerenter="active = mark.index" @pointerleave="active = undefined" @click="select(mark.index)" @keydown.enter="select(mark.index)" @keydown.space.prevent="select(mark.index)">
        <title>{{ mark.label }}</title>
        <circle v-if="mark.point" :cx="mark.point[0]" :cy="mark.point[1]" :r="(selected === mark.index ? 8 : 5) / camera.scale" vector-effect="non-scaling-stroke" />
        <path v-else :d="mark.path" :class="mark.kind" fill-rule="evenodd" vector-effect="non-scaling-stroke" />
        <path v-if="mark.kind === 'line'" :d="mark.path" class="line-target" vector-effect="non-scaling-stroke" />
      </g>
    </svg>
    <div class="map-tools" aria-label="Map controls">
      <button type="button" aria-label="Zoom in" :disabled="camera.scale >= 7" @click="zoom(1.5)">+</button>
      <button type="button" aria-label="Zoom out" :disabled="camera.scale <= 1" @click="zoom(1 / 1.5)">−</button>
      <button type="button" aria-label="Reset map view" @click="camera = initial()">Reset</button>
    </div>
    <span v-if="active !== undefined && features[active]" class="map-legend">{{ features[active].label }}</span>
  </div>
</template>

<style scoped>
.result-map{position:relative;overflow:hidden;background:#d7e8e8;color:#244650}
.map{display:block;width:100%;height:auto;aspect-ratio:800/510;user-select:none;touch-action:pan-y}
.zoomed{cursor:grab;touch-action:none}.zoomed:active{cursor:grabbing}
.country{fill:#dfded0;stroke:#9caca2;stroke-width:1}.estonia{fill:#edebd7;stroke:#819989}
.grid,line{fill:none;stroke:#486f70;opacity:.33;stroke-dasharray:3 5;vector-effect:non-scaling-stroke}
text{fill:#335158;font:13px var(--vp-font-family-base);pointer-events:none}
.city-label{font-weight:650;paint-order:stroke;stroke:#e6eadb;stroke-width:3px;stroke-linejoin:round}
.water-label{letter-spacing:.13em;font-size:12px;font-style:italic;fill:#527479}.degree{font-size:10px}
.mark{cursor:pointer}.mark circle{fill:#bc522d;stroke:#fff8e9;stroke-width:1.75}.mark .line{fill:none;stroke:#287e77;stroke-width:2}.mark .polygon{fill:#287e773b;stroke:#287e77;stroke-width:2}
.mark .line-target{fill:none;stroke:transparent;stroke-width:9;pointer-events:stroke}
.mark:is(.picked,:focus-visible) circle{fill:#9d3017;stroke:#2e2116;stroke-width:2}.mark:is(.picked,:focus-visible) :is(.line,.polygon){stroke:#be5029;stroke-width:4}
.map-tools{position:absolute;top:.65rem;right:.65rem;display:flex;gap:.22rem}
.map-tools button,.map-legend{background:var(--surface-1);color:var(--fg-1);border:1px solid var(--border-1);border-radius:.32rem;padding:.24rem .52rem;font-size:.81rem}
.map-tools button:disabled{opacity:.55}.map-legend{position:absolute;bottom:.65rem;right:.65rem;max-width:65%;pointer-events:none}
:global(.dark) .result-map{background:#203c44}:global(.dark) .country{fill:#334740;stroke:#577266}:global(.dark) .estonia{fill:#425749;stroke:#7a9383}
:global(.dark) text{fill:#d7e3d8;stroke:none}:global(.dark) .water-label{fill:#9abfc5}:global(.dark) .grid,:global(.dark) line{stroke:#b0d1c8}
</style>
