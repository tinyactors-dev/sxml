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
</script>

<template>
  <div class="architecture-scroll">
    <svg class="architecture-board" viewBox="0 0 780 462" role="group"
      aria-label="SXML architecture. Choose a component to open its guide.">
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
      <a v-for="node in nodes" :key="node.label" :href="node.href" :aria-label="node.label + '. ' + node.note">
        <rect :x="node.x" :y="node.y" :width="node.width" height="72" />
        <text :x="node.x + 14" :y="node.y + 30" class="label">{{ node.label }}</text>
        <text :x="node.x + 14" :y="node.y + 53" class="annotation">{{ node.note }}</text>
      </a>
    </svg>
  </div>
</template>

<style scoped>
.architecture-scroll { overflow-x: auto; margin: 24px 0 32px; border: 1px solid var(--border-1, var(--vp-c-divider)); }
.architecture-board { color: var(--fg-1, var(--vp-c-text-1)); display: block; min-width: 650px; width: 100%; }
.paper { fill: var(--surface-1, var(--vp-c-bg-soft)); }
.grid-dot { fill: currentColor; opacity: .14; }
.traces { stroke: var(--fg-2, var(--vp-c-text-2)); }
.data-trace { stroke: var(--accent, var(--vp-c-brand-1)); stroke-width: 2; }
.junctions { fill: var(--accent, var(--vp-c-brand-1)); }
.label, .caption { fill: currentColor; font-weight: 600; }
.caption { font-size: 24px; }
.label { font-size: 17px; }
.annotation { font-family: var(--vp-font-family-mono); fill: var(--fg-2, var(--vp-c-text-2)); font-size: 12px; }
a rect { fill: var(--vp-c-bg); stroke: var(--fg-2, var(--vp-c-text-2)); }
a:hover rect, a:focus-visible rect { stroke: var(--accent, var(--vp-c-brand-1)); stroke-width: 3; }
a:hover .label, a:focus-visible .label { text-decoration: underline; }
</style>
