<script setup lang="ts">
const nodes = [
  { href: '/guide/streaming', x: 27, y: 108, width: 184, label: 'Readers & parsers', note: 'XML, EXI, builder events' },
  { href: '/guide/execution', x: 282, y: 108, width: 215, label: 'XDM values', note: 'Nodes, sequences, maps' },
  { href: '/guide/formats', x: 571, y: 108, width: 182, label: 'Output', note: 'Serialize or stream' },
  { href: '/guide/source-code', x: 27, y: 231, width: 184, label: 'Source grammars', note: 'Tree-sitter and iXML' },
  { href: '/guide/execution#follow-the-execution-path', x: 282, y: 231, width: 215, label: 'Compiler & evaluator', note: 'XPath, XQuery, XSLT → IR' },
  { href: '/guide/storage', x: 571, y: 231, width: 182, label: 'Snapshot storage', note: 'Prepared range reads' },
  { href: '/guide/validation', x: 27, y: 354, width: 184, label: 'Validation', note: 'DTD, XSD, Schematron' },
  { href: '/guide/hosts', x: 282, y: 354, width: 471, label: 'Host services', note: 'C, CLI and JavaScript/Wasm · allocation, I/O, resolution' },
]
function boxStyle(node: (typeof nodes)[number]) {
  const scale = (value: number, dimension: number) => value / dimension * 100 + '%'
  return {
    left: scale(node.x, 780), top: scale(node.y, 462),
    width: scale(node.width, 780), height: scale(72, 462),
  }
}
</script>

<template>
  <p class="architecture-hint">Scroll the diagram sideways, or choose a component below.</p>
  <div class="architecture-scroll" role="group" aria-label="SXML architecture">
    <div class="architecture-frame">
      <svg class="architecture-board" viewBox="0 0 780 462" aria-hidden="true">
        <defs>
          <pattern id="architecture-grid" width="12" height="12" patternUnits="userSpaceOnUse">
            <circle cx="2" cy="2" r="0.75" class="grid-dot" />
          </pattern>
        </defs>
        <rect width="780" height="462" class="paper" />
        <rect width="780" height="462" fill="url(#architecture-grid)" />
        <text x="27" y="46" class="caption">SXML architecture</text>
        <text x="27" y="73" class="annotation">Select a component to follow its contract.</text>
        <g fill="none" stroke-width="1.5" class="traces" aria-hidden="true">
          <path class="data-trace" d="M211 144H282 M497 144H571 M389 180V231 M211 267H244V162H282" />
          <path d="M497 267H571 M389 303V354 M662 303V354 M119 354V331H248V294H282" />
          <path d="M119 180V231" stroke-dasharray="4 5" />
        </g>
        <g class="junctions" aria-hidden="true">
          <circle cx="244" cy="162" r="3" /><circle cx="389" cy="206" r="3" />
          <circle cx="389" cy="330" r="3" /><circle cx="662" cy="330" r="3" />
        </g>
        <g v-for="node in nodes" :key="node.label" class="component">
          <rect :x="node.x" :y="node.y" :width="node.width" height="72" />
          <text :x="node.x + 14" :y="node.y + 30" class="label">{{ node.label }}</text>
          <text :x="node.x + 14" :y="node.y + 53" class="annotation">{{ node.note }}</text>
        </g>
      </svg>
      <a v-for="node in nodes" :key="node.label" class="architecture-target"
        :href="node.href" :style="boxStyle(node)" :aria-label="node.label + '. ' + node.note"
        target="_self"></a>
    </div>
  </div>
  <ul class="architecture-links" aria-label="Architecture components">
    <li v-for="node in nodes" :key="node.label">
      <a :href="node.href">{{ node.label }}</a>
      <span>{{ node.note }}</span>
    </li>
  </ul>
</template>

<style scoped>
.architecture-scroll { overflow-x: auto; margin: 24px 0 32px; border: 1px solid var(--border-1, var(--vp-c-divider)); }
.architecture-board { color: var(--fg-1, var(--vp-c-text-1)); display: block; width: 100%; }
.paper { fill: var(--surface-1, var(--vp-c-bg-soft)); }
.grid-dot { fill: currentColor; opacity: .14; }
.traces { stroke: var(--fg-2, var(--vp-c-text-2)); }
.data-trace { stroke: var(--accent, var(--vp-c-brand-1)); stroke-width: 2; }
.junctions { fill: var(--accent, var(--vp-c-brand-1)); }
.label, .caption { fill: currentColor; font-weight: 600; }
.caption { font-size: 24px; }
.label { font-size: 17px; }
.annotation { font-family: var(--vp-font-family-mono); fill: var(--fg-2, var(--vp-c-text-2)); font-size: 12px; }
.component rect { fill: var(--vp-c-bg); stroke: var(--fg-2, var(--vp-c-text-2)); }
.architecture-frame { position: relative; }
.architecture-target { position: absolute; }
.architecture-target:hover, .architecture-target:focus-visible { outline: 2px solid var(--accent, var(--vp-c-brand-1)); }
.architecture-links, .architecture-hint { display: none; }
@media (max-width: 700px) {
  .architecture-hint { display: block; font-size: .9rem; }
  .architecture-scroll { margin: 8px 0 12px; }
  .architecture-frame { min-width: 650px; }
  .architecture-links { display: grid; grid-template-columns: repeat(auto-fit, minmax(140px, 1fr)); gap: 8px; padding: 0; list-style: none; }
  .architecture-links li { margin: 0; padding: 8px; border: 1px solid var(--vp-c-divider); }
  .architecture-links a, .architecture-links span { display: block; }
  .architecture-links span { font-size: .85rem; color: var(--vp-c-text-2); }
}
</style>
