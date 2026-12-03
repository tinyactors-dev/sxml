<script setup lang="ts">
import { computed } from 'vue'
import type { GraphEdge, GraphNode } from './result-data'

const props = defineProps<{ nodes: GraphNode[]; edges: GraphEdge[]; selected?: number }>()
const emit = defineEmits<{ select: [index: number] }>()
const groups = computed(() => {
  const grouped = new Map<string, GraphNode[]>()
  for (const node of props.nodes) {
    if (!grouped.has(node.group)) grouped.set(node.group, [])
    grouped.get(node.group)!.push(node)
  }
  return [...grouped]
})
const diagram = computed(() => {
  const columns = groups.value
  const layered = columns.length > 1 && columns.length <= 6
  const height = layered ? Math.max(240, Math.max(...columns.map(([, nodes]) => nodes.length)) * 27 + 54) : 360
  const nodes = layered ? columns.flatMap(([, nodes], column) => nodes.map((node, row) => ({
    ...node, x: 116 + column * 368 / (columns.length - 1), y: 30 + (row + .5) * (height - 46) / nodes.length,
  }))) : props.nodes.map((node, index) => {
    const angle = 2 * Math.PI * index / props.nodes.length - Math.PI / 2
    return { ...node, x: 300 + 218 * Math.cos(angle), y: 180 + 143 * Math.sin(angle) }
  })
  const positions = new Map(nodes.map(node => [node.id, node]))
  const edges = props.edges.map(edge => ({ ...edge, from: positions.get(edge.source)!, to: positions.get(edge.target)! }))
  return { height, nodes, edges, layered }
})
const active = computed(() => diagram.value.nodes.find(node => node.index === props.selected))
const related = computed(() => active.value ? diagram.value.edges.filter(edge => edge.source === active.value?.id || edge.target === active.value?.id) : [])

function edgePath(edge: typeof diagram.value.edges[number]) {
  const { from, to } = edge
  return edge.source === edge.target ? `M${from.x - 4} ${from.y}c-24 -21 36 -21 8 0`
    : `M${from.x} ${from.y}L${to.x} ${to.y}`
}
</script>

<template>
  <div class="graph">
    <div class="graph-viewport">
      <svg :viewBox="`0 0 600 ${diagram.height}`" role="group" aria-label="Relationship graph">
        <g v-if="diagram.layered" aria-hidden="true">
          <text v-for="([group], index) in groups" :key="group" :x="116 + index * 368 / (groups.length - 1)" y="18" text-anchor="middle" class="group">{{ group }}</text>
        </g>
        <path v-for="(edge, index) in diagram.edges" :key="index" :d="edgePath(edge)"
          :class="{ active: related.includes(edge), muted: active && !related.includes(edge), alert: edge.alert }">
          <title>{{ edge.from.label }} → {{ edge.to.label }}{{ edge.label ? ' · ' + edge.label : '' }}</title>
        </path>
        <g v-for="node in diagram.nodes" :key="node.id" class="graph-node" tabindex="0" role="button"
          :aria-label="node.label" :aria-pressed="selected === node.index"
          @click="emit('select', node.index)" @keydown.enter="emit('select', node.index)" @keydown.space.prevent="emit('select', node.index)">
          <title>{{ node.label }}</title>
          <circle :cx="node.x" :cy="node.y" r="7" />
          <text v-if="diagram.layered || diagram.nodes.length <= 12" :x="node.x + (node.x > 300 ? 12 : -12)" :y="node.y + 4"
            :text-anchor="node.x > 300 ? 'start' : 'end'">{{ node.caption.length > 16 ? node.caption.slice(0, 15) + '…' : node.caption }}</text>
        </g>
      </svg>
    </div>
    <div v-if="active" class="connections">
      <strong>{{ active.label }}</strong>
      <ul v-if="related.length">
        <li v-for="(edge, index) in related" :key="index">{{ edge.from.label }} → {{ edge.to.label }}<span v-if="edge.label"> · {{ edge.label }}</span></li>
      </ul>
      <span v-else>No connections.</span>
    </div>
    <p v-else>Select a node to inspect its connections.</p>
  </div>
</template>

<style scoped>
.graph-viewport{max-height:30rem;overflow:auto}.graph svg{display:block;width:100%;height:auto;min-width:320px}
.graph path{stroke:var(--border-2);stroke-width:1.25;fill:none}.graph path.active{stroke:var(--accent);stroke-width:2.5}.graph path.muted{opacity:.33}
.graph path.alert{stroke:var(--vp-c-danger-1);stroke-width:2.5}
.graph-node{cursor:pointer}.graph-node circle{fill:var(--accent);stroke:var(--surface-1);stroke-width:2}.graph-node:is(:focus-visible,[aria-pressed=true]) circle{stroke:var(--fg-1);stroke-width:3}
.graph text{fill:var(--fg-2);font:11px var(--vp-font-family-base)}.graph .group{fill:var(--fg-1);font-size:13px;font-weight:650}
.connections,.graph p{margin:0;padding:.6rem .8rem;font-size:.83rem;border-top:1px solid var(--border-1)}
.connections ul{max-height:11rem;overflow:auto;font-size:.8rem;margin:.25rem 0;padding-left:1rem}
</style>
