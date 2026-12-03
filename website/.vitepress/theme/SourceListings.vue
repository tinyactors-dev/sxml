<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref, shallowRef, watch } from 'vue'
import { withBase } from 'vitepress'

interface Listing {
  code: string
  palette: string[]
  highlights: [start: number, end: number, color: number][]
}

const groups = [
  { label: 'C compiler lab', prefix: 'c-lab/' },
  { label: 'Workbook XML', prefix: 'xl/' },
  { label: 'Compiler and examples', prefix: '' },
  { label: 'Base build', prefix: 'base/' },
  { label: 'One-off build', prefix: 'one-off/' },
  { label: 'Expected values', prefix: 'expected/' },
]
const files = ref<string[]>([])
const filter = ref('')
const selected = ref('')
const listing = shallowRef<Listing | null>(null)
const catalogError = ref('')
const fileError = ref('')
const clipboardStatus = ref('')
const codeScroll = ref<HTMLElement>()
const filePicker = ref<HTMLDetailsElement>()
const hasAside = ref(false)
let asideMedia: MediaQueryList | undefined
let catalogRequest: AbortController | undefined
const lineNumbers = computed(() => listing.value === null ? '' :
  listing.value.code.replace(/\n$/, '').split('\n').map((_, index) => index + 1).join('\n'))
const escapeCode = (text: string) => text.replaceAll('&', '&amp;').replaceAll('<', '&lt;')
const highlighted = computed(() => {
  if (!listing.value) return ''
  const { code, palette, highlights } = listing.value
  const styles = palette.map(color => /^var\(--code-token-[a-z-]+\)$/.test(color) ? color : 'inherit')
  const parts = []
  let previous = 0
  for (const [start, end, color] of highlights) {
    parts.push(escapeCode(code.slice(previous, start)),
      `<span style="color:${styles[color]}">${escapeCode(code.slice(start, end))}</span>`)
    previous = end
  }
  parts.push(escapeCode(code.slice(previous)))
  return parts.join('')
})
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

function assetLink(path: string, suffix: '.json' | '.txt') {
  return withBase('/book/listing-data/files/' + path.split('/').map(encodeURIComponent).join('/') + suffix)
}

function updateAside() {
  hasAside.value = asideMedia?.matches ?? false
}

function readLocation() {
  const requested = new URLSearchParams(window.location.search).get('file')
  selected.value = requested && files.value.includes(requested) ? requested : 'compile.xq'
}

function openFile(event: MouseEvent, path: string) {
  if (event.button !== 0 || event.altKey || event.ctrlKey || event.metaKey || event.shiftKey) return
  event.preventDefault()
  if (!hasAside.value && filePicker.value) {
    filePicker.value.open = false
    codeScroll.value?.focus()
  }
  if (selected.value === path) return
  window.history.replaceState({ ...window.history.state, scrollPosition: window.scrollY }, '')
  window.history.pushState({}, '', fileLink(path))
  selected.value = path
}

async function copyFile() {
  if (listing.value === null) return
  try {
    await navigator.clipboard.writeText(listing.value.code)
    clipboardStatus.value = 'Copied'
  } catch {
    clipboardStatus.value = 'Could not copy the file'
  }
}

watch(selected, async (path, _, onCleanup) => {
  const controller = new AbortController()
  onCleanup(() => controller.abort())
  listing.value = null
  fileError.value = ''
  clipboardStatus.value = ''
  codeScroll.value?.scrollTo(0, 0)
  try {
    const response = await fetch(assetLink(path, '.json'), { signal: controller.signal })
    if (!response.ok) throw new Error('Missing listing')
    const file: Listing = await response.json()
    if (!controller.signal.aborted) listing.value = file
  } catch {
    if (!controller.signal.aborted) fileError.value = 'This file could not be loaded.'
  }
})

onMounted(async () => {
  asideMedia = window.matchMedia('(min-width: 1280px)')
  updateAside()
  asideMedia.addEventListener('change', updateAside)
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
  asideMedia?.removeEventListener('change', updateAside)
  window.removeEventListener('popstate', readLocation)
})
</script>

<template>
  <div class="source-listings">
    <details ref="filePicker" class="source-picker">
      <summary>Browse source files</summary>
      <Teleport to="#book-source-tree" :disabled="!hasAside" defer>
        <nav class="source-files vp-raw" aria-label="Source files">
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
              class="source-file"
              @click="openFile($event, file)"
            >{{ file.slice(group.prefix.length) }}</a>
          </details>
        </nav>
      </Teleport>
    </details>

    <section class="source-reader" aria-label="File contents">
      <header class="source-toolbar">
        <span class="source-path">{{ selected || 'Source file' }}</span>
        <div v-if="listing !== null" class="source-actions">
          <button type="button" @click="copyFile">Copy</button>
          <a :href="assetLink(selected, '.txt')" :download="selected.split('/').at(-1)">Download</a>
        </div>
        <span class="clipboard-status" role="status">{{ clipboardStatus }}</span>
      </header>
      <div ref="codeScroll" class="source-scroll" tabindex="0" role="region" aria-label="Scrollable code">
        <p v-if="catalogError || fileError" role="status">{{ catalogError || fileError }}</p>
        <p v-else-if="listing === null" role="status">Loading file…</p>
        <div v-else class="source-code">
          <pre class="source-lines" aria-hidden="true">{{ lineNumbers }}</pre>
          <pre class="source-highlight"><code v-html="highlighted"></code></pre>
        </div>
      </div>
    </section>
  </div>
</template>

<style scoped>
:global(.VPDoc.has-sidebar.has-aside:has(.source-listings) .content-container) {
  max-width: none;
}
@media (min-width: 960px) {
  :global(.VPDoc:has(.source-listings) .content) {
    min-width: 0;
    padding-inline: 0;
  }
}
@media (min-width: 1280px) {
  :global(.VPDoc:has(.source-listings) .aside) { flex: 0 0 256px; }
  .source-picker { display: none; }
}
.source-picker,
.source-reader {
  margin: 1.25rem 0;
  overflow: hidden;
  border: 1px solid var(--border-2);
  border-radius: .5rem;
  background: var(--surface-1);
  font-size: .85rem;
  line-height: 1.5;
}
.source-picker > summary {
  margin: 0;
  padding: .55rem .7rem;
  cursor: pointer;
  font-weight: 600;
}
.source-files {
  max-height: calc(100dvh - var(--vp-nav-height) - 6rem);
  overflow: auto;
  border: 1px solid var(--border-1);
  border-radius: .5rem;
  background: var(--surface-1);
  font-size: .85rem;
  line-height: 1.5;
}
.source-picker .source-files {
  max-height: min(50dvh, 24rem);
  border-width: 1px 0 0;
  border-radius: 0;
}
.source-search {
  position: sticky;
  top: 0;
  z-index: 1;
  display: grid;
  gap: .35rem;
  padding: .7rem;
  background: var(--surface-1);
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
.source-files .source-file {
  display: block;
  padding: .3rem .5rem .3rem 1.35rem;
  overflow-wrap: anywhere;
  color: var(--vp-c-text-1);
  font: .75rem/1.5 var(--vp-font-family-mono);
  text-decoration: none;
}
.source-file:hover,
.source-file[aria-current="page"] {
  background: var(--accent-subtle);
  color: var(--accent-fg);
}
.source-file[aria-current="page"] {
  box-shadow: inset 3px 0 var(--accent);
}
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
  min-height: 16rem;
  max-height: max(20rem, calc(100dvh - 13rem));
  overflow: auto;
  background: var(--surface-code);
}
.source-files p, .source-reader p { margin: .75rem; }
.source-code {
  display: flex;
  align-items: flex-start;
  min-width: max-content;
}
.source-lines,
.source-highlight,
.source-highlight code {
  margin: 0;
  border-radius: 0;
  background: none;
  color: var(--code-fg);
  font: .8rem/1.6 var(--vp-font-family-mono);
  white-space: pre;
}
.source-lines,
.source-highlight { padding: .6rem .75rem; }
.source-highlight code { padding: 0; }
.source-lines {
  position: sticky;
  left: 0;
  min-width: 3.25rem;
  border-right: 1px solid var(--border-1);
  background: var(--surface-2);
  color: var(--vp-c-text-2);
  text-align: right;
  user-select: none;
}
.source-listings :focus-visible,
.source-files :focus-visible {
  outline: 2px solid var(--accent);
  outline-offset: -2px;
}
</style>
