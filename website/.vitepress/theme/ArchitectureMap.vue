<script setup lang="ts">
const flow = [
  {
    href: '/guide/streaming', title: 'Read the input',
    detail: 'Parse a document into a tree or process it as it arrives.',
    icon: 'M6 3h8l4 4v14H6z M14 3v5h4 M9 12h6 M9 16h6',
  },
  {
    href: '/guide/execution#follow-the-execution-path', title: 'Run a program',
    detail: 'Select, compute, or reshape data with XPath, XQuery, or XSLT.',
    icon: 'm8 6-5 6 5 6 m8-12 5 6-5 6 m-3-14-2 16',
  },
  {
    href: '/guide/formats', title: 'Send the result',
    detail: 'Write XML, JSON, HTML, or another output format.',
    icon: 'M3 9V5h14v4 M3 15v4h14v-4 M8 12h13 m-4-4 4 4-4 4',
  },
]

const related = [
  { href: '/guide/source-code', title: 'Source grammars', detail: 'Turn code or other text into trees.' },
  { href: '/guide/validation', title: 'Validation', detail: 'Check the structure and rules of a document.' },
  { href: '/guide/storage', title: 'Snapshot storage', detail: 'Prepare and reuse data for repeated queries.' },
]
</script>

<template>
  <figure class="architecture-sheet" aria-label="The path from input to output in SXML">
    <ol class="architecture-flow">
      <li v-for="(node, index) in flow" :key="node.href">
        <a class="architecture-card" :href="node.href" target="_self">
          <svg class="architecture-icon" viewBox="0 0 24 24" fill="none" aria-hidden="true">
            <path :d="node.icon" />
          </svg>
          <strong>{{ node.title }}</strong>
          <span>{{ node.detail }}</span>
        </a>
        <svg v-if="index < flow.length - 1" class="architecture-arrow" viewBox="0 0 24 16"
          fill="none" aria-hidden="true"><path d="M1 8h20m-6-5 6 5-6 5" /></svg>
      </li>
    </ol>

    <svg class="architecture-pin" viewBox="0 0 16 24" fill="none" aria-hidden="true">
      <path d="M8 0v24" /><circle cx="8" cy="12" r="2.5" />
    </svg>
    <a class="architecture-model" href="/guide/execution#understand-what-travels-through-a-query" target="_self">
      <strong>Shared data model <span class="architecture-abbr">(XDM)</span></strong>
      <span>Trees, strings, numbers, maps, and other values move between these steps.</span>
    </a>

    <div class="architecture-related">
      <a v-for="node in related" :key="node.href" :href="node.href" target="_self">
        <strong>{{ node.title }} <span aria-hidden="true">→</span></strong>
        <span>{{ node.detail }}</span>
      </a>
    </div>

    <a class="architecture-host" href="/guide/hosts" target="_self">
      <strong>Host services</strong>
      <span>The CLI, a native app, or JavaScript provides access to memory and resources.</span>
      <span aria-hidden="true">→</span>
    </a>
  </figure>
</template>

<style scoped>
.architecture-sheet {
  --trace: var(--accent-fg, var(--vp-c-brand-1));
  --hairline: var(--border-1, var(--vp-c-divider));
  margin: 28px 0 32px;
  padding: clamp(14px, 3vw, 26px);
  border: 1px solid var(--hairline);
  background: var(--vp-c-bg-soft);
}
.architecture-sheet a {
  display: block;
  color: var(--vp-c-text-1);
  text-decoration: none;
  font-weight: 400;
  font-size: .89rem;
  line-height: 1.45;
}
.architecture-sheet a:hover,
.architecture-sheet a:focus-visible { border-color: var(--trace); }
.architecture-sheet a:focus-visible { outline: 2px solid var(--trace); outline-offset: 3px; }
.architecture-sheet strong { display: block; font-size: 1rem; line-height: 1.35; }
.architecture-sheet a > span { display: block; margin-top: 5px; color: var(--vp-c-text-2); }
.architecture-flow, .architecture-related {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 24px;
}
.architecture-sheet .architecture-flow { margin: 0; padding: 0; list-style: none; }
.architecture-sheet .architecture-flow li { position: relative; margin: 0; }
.architecture-card {
  height: 100%;
  padding: 14px;
  background: var(--vp-c-bg);
  border: 1px solid var(--hairline);
  border-top: 2px solid var(--trace);
}
.architecture-icon {
  display: block;
  width: 23px;
  height: 23px;
  margin-bottom: 12px;
  color: var(--trace);
  stroke: currentColor;
  stroke-width: 1.35;
  stroke-linejoin: round;
}
.architecture-arrow {
  position: absolute;
  top: 50%;
  left: 100%;
  width: 24px;
  height: 16px;
  transform: translateY(-50%);
  color: var(--trace);
  stroke: currentColor;
  stroke-width: 1.4;
}
.architecture-pin {
  display: block;
  margin: 0 auto;
  width: 16px;
  height: 24px;
  stroke: var(--trace);
  stroke-width: 1.3;
}
.architecture-pin circle { fill: var(--vp-c-bg-soft); }
.architecture-model {
  margin: 0 auto;
  max-width: 360px;
  padding: 11px 14px;
  text-align: center;
  border: 1px solid var(--hairline);
  background: var(--vp-c-brand-soft);
}
.architecture-abbr { color: var(--vp-c-text-2); font-weight: 400; }
.architecture-related {
  margin-top: 22px;
  padding-top: 14px;
  border-top: 1px solid var(--hairline);
  gap: 9px;
}
.architecture-related a { padding: 10px 11px; border: 1px solid transparent; }
.architecture-related strong > span { color: var(--trace); font-size: .82em; }
.architecture-sheet .architecture-host {
  display: flex;
  gap: 9px 14px;
  align-items: baseline;
  padding: 11px 14px;
  margin-top: 14px;
  border: 1px dashed var(--hairline);
}
.architecture-host strong { flex-shrink: 0; }
.architecture-sheet .architecture-host > span { margin-top: 0; }
.architecture-host > span:last-child { color: var(--trace); margin-left: auto; }
@media (max-width: 640px) {
  .architecture-flow, .architecture-related { grid-template-columns: 1fr; }
  .architecture-card { padding: 11px 12px 11px 49px; }
  .architecture-icon { position: absolute; top: 12px; left: 13px; }
  .architecture-arrow { top: 100%; left: 50%; transform: translate(-50%, 4px) rotate(90deg); }
  .architecture-related { gap: 0; }
  .architecture-related a { padding: 7px 4px; }
  .architecture-sheet .architecture-host { display: block; }
  .architecture-sheet .architecture-host > span:last-child { display: none; }
}
</style>
