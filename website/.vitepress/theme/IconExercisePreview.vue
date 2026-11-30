<script setup lang="ts">
import { computed, onMounted, ref } from 'vue'

const props = defineProps<{ source: string; output?: string; compare?: boolean }>()
const mounted = ref(false)
const theme = ref<'light' | 'dark'>('dark')
onMounted(() => { mounted.value = true })

const svgNamespace = 'http://www.w3.org/2000/svg'
const foreground = computed(() => theme.value === 'dark' ? '#b9a5ff' : '#5140a0')
const matches = computed(() => {
  if (props.compare || props.output === undefined) return null
  try {
    const ids: unknown = JSON.parse(props.output)
    return Array.isArray(ids) ? new Set(ids.filter(id => typeof id === 'string')) : null
  } catch {
    return null
  }
})

function icons(markup: string) {
  const sprite = new DOMParser().parseFromString(markup, 'image/svg+xml').documentElement
  if (sprite.localName !== 'svg' || sprite.namespaceURI !== svgNamespace) return []
  const definitions = Array.from(sprite.children).filter(el => el.localName === 'defs' && el.namespaceURI === svgNamespace)
  return Array.from(sprite.getElementsByTagNameNS(svgNamespace, 'symbol')).flatMap((symbol, index) => {
    const id = symbol.getAttribute('id')?.trim()
    if (!id) return []
    const image = sprite.ownerDocument.createElementNS(svgNamespace, 'svg')
    image.setAttribute('viewBox', symbol.getAttribute('viewBox') || '0 0 24 24')
    image.setAttribute('color', foreground.value)
    for (const name of ['fill', 'stroke', 'stroke-width', 'preserveAspectRatio']) {
      const value = symbol.getAttribute(name) ?? sprite.getAttribute(name)
      if (value !== null) image.setAttribute(name, value)
    }
    for (const node of [...definitions, ...Array.from(symbol.childNodes)]) image.appendChild(node.cloneNode(true))
    // Render editable SVG in image mode so it stays separate from the page DOM.
    const src = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(new XMLSerializer().serializeToString(image))
    return [{ id, index, src }]
  })
}

const sheets = computed(() => {
  if (!mounted.value) return []
  const original = { name: props.compare ? 'Original sprite' : 'Icon sprite', icons: icons(props.source) }
  return props.compare && props.output !== undefined
    ? [original, { name: 'Transformed sprite', icons: icons(props.output) }]
    : [original]
})
</script>

<template>
  <section class="icon-preview" :class="'preview-' + theme" aria-label="Icon preview">
    <div class="preview-toolbar">
      <strong>Icon preview</strong>
      <div class="theme-options" role="group" aria-label="Icon theme">
        <button type="button" :aria-pressed="theme === 'light'" @click="theme = 'light'">Light</button>
        <button type="button" :aria-pressed="theme === 'dark'" @click="theme = 'dark'">Dark</button>
      </div>
    </div>
    <div class="preview-sheets" :class="{ comparison: compare }">
      <section v-for="sheet in sheets" :key="sheet.name" class="icon-sheet" :aria-label="sheet.name">
        <strong v-if="compare">{{ sheet.name }}</strong>
        <ul v-if="sheet.icons.length" class="icon-grid">
          <li v-for="icon in sheet.icons" :key="icon.index" :class="{ matched: matches?.has(icon.id) }">
            <img :src="icon.src" alt="" width="42" height="42" />
            <span>{{ icon.id }}</span>
            <small v-if="matches?.has(icon.id)">Matched</small>
          </li>
        </ul>
        <p v-else>No named SVG symbols to preview.</p>
      </section>
      <div v-if="mounted && compare && output === undefined" class="preview-empty">
        Run XSLT to compare the transformed sprite.
      </div>
    </div>
  </section>
</template>

<style scoped>
.icon-preview { min-width: 0; border: 1px solid var(--border-2); border-radius: .4rem; overflow: hidden; }
.preview-toolbar { display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: .55rem; padding: .6rem .75rem; }
.theme-options { display: flex; gap: .25rem; }
.theme-options button { border: 1px solid var(--border-2); border-radius: .25rem; padding: .15rem .55rem; }
.theme-options button[aria-pressed='true'] { background: var(--accent-subtle); color: var(--accent-fg); }
.preview-sheets { display: grid; gap: .65rem; padding: .75rem; background: #222039; color: #f0edff; }
.preview-light .preview-sheets { background: #f2effa; color: #26223d; }
.icon-sheet, .preview-empty { min-width: 0; border: 1px solid currentColor; border-radius: .3rem; padding: .55rem; }
.icon-sheet > strong { display: block; margin-bottom: .45rem; }
.icon-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(4.1rem, 1fr)); gap: .35rem; padding: 0; margin: 0; list-style: none; }
.icon-grid li { display: grid; justify-items: center; align-content: start; gap: .15rem; min-width: 0; padding: .4rem .1rem; border: 1px solid transparent; border-radius: .3rem; overflow-wrap: anywhere; }
.icon-grid img { display: block; }
.icon-grid .matched { border-color: currentColor; background: #ffffff1a; }
.icon-grid small { font-size: .75em; }
.preview-empty { display: grid; place-items: center; text-align: center; }
@media (min-width: 760px) {
  .preview-sheets.comparison { grid-template-columns: repeat(2, minmax(0, 1fr)); }
}
</style>
