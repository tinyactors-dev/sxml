<script setup lang="ts">
import { onMounted, onUnmounted, ref, shallowRef } from 'vue'
import { withBase } from 'vitepress'

type Part = 'structures' | 'datatypes'
type Contents = {
  title: string
  status: string
  original: string
  sections: { id: string; title: string }[]
}

const props = defineProps<{ part: Part }>()
const directory = '/reference/standards/xsd-1.1/'
const otherPart = props.part === 'structures' ? 'datatypes' : 'structures'
const otherTitle = props.part === 'structures' ? 'Datatypes' : 'Structures'
const contents = shallowRef<Contents>()
const source = ref<string>()
const reader = ref<HTMLIFrameElement>()
const outline = ref<HTMLDetailsElement>()
const failed = ref(false)
let requests: AbortController | undefined

async function fetchMirror(file: string) {
  const response = await fetch(withBase(directory + file), { signal: requests?.signal })
  if (!response.ok) throw new Error(`Could not load ${file}`)
  return response
}

function syncFragment() {
  const view = reader.value?.contentWindow
  if (!view) return
  if (!window.location.hash) {
    view.scrollTo(0, 0)
    return
  }

  const encoded = window.location.hash.slice(1)
  let id = encoded
  try {
    id = decodeURIComponent(encoded)
  } catch {
    // Some published HTML anchors contain literal percent signs.
  }

  const target = view.document.getElementById(id) ?? view.document.getElementsByName(id)[0]
  if (target) view.scrollTo(0, view.scrollY + target.getBoundingClientRect().top)
}

function jumpTo(hash: string) {
  if (hash !== window.location.hash) {
    window.history.pushState(window.history.state, '', hash || window.location.pathname + window.location.search)
  }
  syncFragment()
}

function jumpFromOutline(id: string) {
  if (outline.value) outline.value.open = false
  jumpTo('#' + encodeURIComponent(id))
  reader.value?.scrollIntoView({ block: 'start' })
}

function followLink(event: MouseEvent) {
  const link = (event.target as Element | null)?.closest('a[href]')
  const href = link?.getAttribute('href')
  if (!href || !contents.value) return

  const url = new URL(href, contents.value.original)
  event.preventDefault()
  if (href.startsWith('#')) {
    jumpTo(url.hash)
    return
  }

  const match = url.hostname === 'www.w3.org' &&
    /^\/TR\/(?:2012\/REC-)?xmlschema11-([12])(?:-20120405)?\/?(?:(?:structures|datatypes)\.html)?$/.exec(url.pathname)
  if (match) {
    const part = match[1] === '1' ? 'structures' : 'datatypes'
    if (part === props.part) jumpTo(url.hash)
    else window.location.assign(withBase(directory + part) + url.hash)
  } else if (['https:', 'http:', 'mailto:'].includes(url.protocol)) {
    window.open(url.href, '_blank', 'noopener,noreferrer')
  }
}

function connectReader() {
  if (!source.value) return
  reader.value?.contentDocument?.addEventListener('click', followLink)
  syncFragment()
}

onMounted(async () => {
  requests = new AbortController()
  window.addEventListener('hashchange', syncFragment)
  try {
    const [index, document] = await Promise.all([
      fetchMirror('contents.json').then(response => response.json()),
      fetchMirror(`${props.part}.w3c.txt`).then(response => response.text())
    ])
    contents.value = index[props.part]
    source.value = document
  } catch {
    if (!requests?.signal.aborted) failed.value = true
  }
})

onUnmounted(() => {
  requests?.abort()
  window.removeEventListener('hashchange', syncFragment)
  reader.value?.contentDocument?.removeEventListener('click', followLink)
})
</script>

<template>
  <p v-if="contents">
    {{ contents.status }} ·
    <a :href="contents.original" target="_blank" rel="noopener noreferrer">Original at W3C</a>
  </p>
  <p><a :href="withBase('/reference/xsd')">XSD guide</a> ·
    <a :href="withBase(directory + otherPart)">XSD 1.1 {{ otherTitle }}</a>
  </p>

  <p v-if="failed" role="alert">The mirror could not load. Reload this page to try again.</p>
  <p v-else-if="!source" role="status">Loading the Recommendation…</p>

  <template v-if="contents && source">
    <details ref="outline" class="xsd-contents">
      <summary>Jump to a section</summary>
      <ul class="vp-raw">
        <li v-for="section in contents.sections" :key="section.id">
          <a :href="'#' + encodeURIComponent(section.id)"
             target="_self"
             @click.prevent="jumpFromOutline(section.id)"
          >{{ section.title }}</a>
        </li>
      </ul>
    </details>
    <iframe
      ref="reader"
      :srcdoc="source"
      :title="contents.title"
      class="xsd-reader"
      sandbox="allow-same-origin"
      referrerpolicy="no-referrer"
      @load="connectReader"
    />
  </template>
</template>

<style scoped>
.xsd-contents {
  margin: 1.25rem 0;
}

.xsd-contents summary {
  cursor: pointer;
  font-weight: 600;
}

.xsd-contents ul {
  list-style: none;
  margin: 0.5rem 0 0;
  padding-left: 1.25rem;
}

.xsd-contents a {
  color: var(--vp-c-brand-1);
}

.xsd-reader {
  display: block;
  width: 100%;
  height: 78vh;
  min-height: 24rem;
  scroll-margin-top: calc(var(--vp-nav-height) + 1rem);
  border: 1px solid var(--vp-c-divider);
  border-radius: 8px;
  background: white;
  color-scheme: light;
}
</style>
