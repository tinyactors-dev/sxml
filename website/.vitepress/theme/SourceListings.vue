<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref, watch } from 'vue'
import { withBase } from 'vitepress'

const groups = [
  { label: 'Workbook XML', prefix: 'xl/' },
  { label: 'Compiler and examples', prefix: '' },
  { label: 'Base build', prefix: 'base/' },
  { label: 'One-off build', prefix: 'one-off/' },
  { label: 'Expected values', prefix: 'expected/' },
]
const files = ref<string[]>([])
const filter = ref('')
const selected = ref('')
const source = ref<string | null>(null)
const catalogError = ref('')
const fileError = ref('')
const clipboardStatus = ref('')
const codeScroll = ref<HTMLElement>()
let catalogRequest: AbortController | undefined
const lineNumbers = computed(() => source.value === null ? '' :
  source.value.replace(/\n$/, '').split('\n').map((_, index) => index + 1).join('\n'))
const matchingGroups = computed(() => {
  const query = filter.value.trim().toLowerCase()
  return groups.map(group => ({
    ...group,
    files: files.value.filter(path =>
      (group.prefix ? path.startsWith(group.prefix) : !path.includes('/')) &&
      path.toLowerCase().includes(query)),
  })).filter(group => group.files.length)
})

function fileLink(path: string) {
  return withBase('/book/listings?file=' + encodeURIComponent(path))
}

function rawLink(path: string) {
  return withBase('/book/listing-data/files/' + path.split('/').map(encodeURIComponent).join('/') + '.txt')
}

function readLocation() {
  const requested = new URLSearchParams(window.location.search).get('file')
  selected.value = requested && files.value.includes(requested) ? requested : 'compile.xq'
}

function openFile(event: MouseEvent, path: string) {
  if (event.button !== 0 || event.altKey || event.ctrlKey || event.metaKey || event.shiftKey) return
  event.preventDefault()
  if (selected.value === path) return
  window.history.replaceState({ ...window.history.state, scrollPosition: window.scrollY }, '')
  window.history.pushState({}, '', fileLink(path))
  selected.value = path
}

async function copyFile() {
  if (source.value === null) return
  try {
    await navigator.clipboard.writeText(source.value)
    clipboardStatus.value = 'Copied'
  } catch {
    clipboardStatus.value = 'Could not copy the file'
  }
}

watch(selected, async (path, _, onCleanup) => {
  const controller = new AbortController()
  onCleanup(() => controller.abort())
  source.value = null
  fileError.value = ''
  clipboardStatus.value = ''
  codeScroll.value?.scrollTo(0, 0)
  try {
    const response = await fetch(rawLink(path), { signal: controller.signal })
    if (!response.ok) throw new Error('Missing listing')
    const text = await response.text()
    if (!controller.signal.aborted) source.value = text
  } catch {
    if (!controller.signal.aborted) fileError.value = 'This file could not be loaded.'
  }
})

onMounted(async () => {
  const controller = new AbortController()
  catalogRequest = controller
  try {
    const response = await fetch(withBase('/book/listing-data/index.json'), { signal: controller.signal })
    if (!response.ok) throw new Error('Missing file index')
    const paths: string[] = await response.json()
    if (controller.signal.aborted) return
    files.value = paths
    readLocation()
    window.addEventListener('popstate', readLocation)
  } catch {
    if (!controller.signal.aborted) catalogError.value = 'The source file list could not be loaded.'
  }
})
onUnmounted(() => {
  catalogRequest?.abort()
  window.removeEventListener('popstate', readLocation)
})
</script>

<template>
  <div class="source-listings">
    <nav class="source-files" aria-label="Source files">
      <label class="source-search">
        <span>Filter files</span>
        <input type="search" v-model="filter" placeholder="e.g. emit.xsl">
      </label>
      <p v-if="catalogError" role="status">{{ catalogError }}</p>
      <p v-else-if="!files.length" role="status">Loading files…</p>
      <p v-else-if="!matchingGroups.length" role="status">No matching files.</p>
      <details
        v-for="group in matchingGroups"
        :key="group.label"
        :open="!!filter.trim() || group.files.includes(selected)"
      >
        <summary>{{ group.label }}</summary>
        <a
          v-for="file in group.files"
          :key="file"
          :href="fileLink(file)"
          :aria-current="file === selected ? 'page' : undefined"
          class="source-file vp-raw"
          @click="openFile($event, file)"
        >{{ file.slice(group.prefix.length) }}</a>
      </details>
    </nav>

    <section class="source-reader" aria-label="File contents">
      <header class="source-toolbar">
        <span class="source-path">{{ selected || 'Source file' }}</span>
        <div v-if="source !== null" class="source-actions">
          <button type="button" @click="copyFile">Copy</button>
          <a :href="rawLink(selected)" :download="selected.split('/').at(-1)">Download</a>
        </div>
        <span class="clipboard-status" role="status">{{ clipboardStatus }}</span>
      </header>
      <div ref="codeScroll" class="source-scroll" tabindex="0" role="region" aria-label="Scrollable code">
        <p v-if="fileError" role="status">{{ fileError }}</p>
        <p v-else-if="selected && source === null" role="status">Loading file…</p>
        <div v-else-if="source !== null" class="source-code">
          <pre class="source-lines" aria-hidden="true">{{ lineNumbers }}</pre>
          <pre><code>{{ source }}</code></pre>
        </div>
      </div>
    </section>
  </div>
</template>

<style scoped>
:global(.VPDoc:has(.source-listings) .content-container) {
  max-width: 64rem;
}
.source-listings {
  display: grid;
  grid-template-columns: minmax(10rem, 32%) minmax(0, 1fr);
  margin: 1.5rem 0;
  overflow: hidden;
  border: 1px solid var(--border-2);
  border-radius: .5rem;
  background: var(--surface-1);
  font-size: .85rem;
  line-height: 1.5;
}
.source-files {
  max-height: 33rem;
  overflow: auto;
  border-right: 1px solid var(--border-1);
}
.source-search {
  display: grid;
  gap: .35rem;
  padding: .7rem;
  font-weight: 600;
}
.source-search input {
  width: 100%;
  padding: .35rem .5rem;
  border: 1px solid var(--border-2);
  border-radius: .3rem;
  background: var(--bg-app);
  font: inherit;
  font-weight: 400;
}
.source-files details { border-top: 1px solid var(--border-1); }
.source-files summary {
  cursor: pointer;
  padding: .48rem .7rem;
  background: var(--surface-2);
  font-weight: 600;
}
.source-listings .source-file {
  display: block;
  padding: .3rem .5rem .3rem 1.35rem;
  overflow-wrap: anywhere;
  color: var(--vp-c-text-1);
  font: .75rem/1.5 var(--vp-font-family-mono);
  text-decoration: none;
}
.source-listings .source-file:hover,
.source-listings .source-file[aria-current="page"] {
  background: var(--accent-subtle);
  color: var(--accent-fg);
}
.source-listings .source-file[aria-current="page"] {
  box-shadow: inset 3px 0 var(--accent);
}
.source-reader { min-width: 0; }
.source-toolbar {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: space-between;
  gap: .35rem .65rem;
  padding: .55rem .7rem;
  border-bottom: 1px solid var(--border-1);
}
.source-path {
  overflow-wrap: anywhere;
  font: 600 .8rem/1.5 var(--vp-font-family-mono);
}
.source-actions { display: flex; gap: .25rem; }
.source-actions button,
.source-listings .source-actions a {
  padding: .25rem .4rem;
  border: 1px solid var(--border-2);
  border-radius: .25rem;
  color: var(--vp-c-text-1);
  font-size: .75rem;
  text-decoration: none;
}
.clipboard-status { color: var(--accent-fg); font-size: .75rem; }
.clipboard-status:empty { display: none; }
.source-scroll {
  min-height: 23rem;
  max-height: 30rem;
  overflow: auto;
  background: var(--surface-code);
}
.source-listings p { margin: .75rem; }
.source-code {
  display: flex;
  align-items: flex-start;
  min-width: max-content;
}
.source-listings .source-code pre,
.source-listings .source-code code {
  margin: 0;
  border-radius: 0;
  background: none;
  color: var(--code-fg);
  font: .8rem/1.6 var(--vp-font-family-mono);
  white-space: pre;
}
.source-listings .source-code pre { padding: .6rem .75rem; }
.source-listings .source-code code { padding: 0; }
.source-listings .source-code .source-lines {
  position: sticky;
  left: 0;
  min-width: 3.25rem;
  border-right: 1px solid var(--border-1);
  background: var(--surface-2);
  color: var(--vp-c-text-2);
  text-align: right;
  user-select: none;
}
.source-listings :focus-visible {
  outline: 2px solid var(--accent);
  outline-offset: -2px;
}
@media (max-width: 640px) {
  .source-listings { grid-template-columns: minmax(0, 1fr); }
  .source-files {
    max-height: 14rem;
    border-right: 0;
    border-bottom: 1px solid var(--border-1);
  }
}
</style>
