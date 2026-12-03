<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { highlightXPath } from './highlight-xpath'
import type { SourceSpan } from './result-data'
import { highlightXml, highlightTypeScript } from './highlight-source'

const props = defineProps<{ rows: number; disabled: boolean; label?: string; language?: 'xpath' | 'typescript'; marker?: SourceSpan }>()
const value = defineModel<string>({ required: true })
const input = ref<HTMLTextAreaElement>()
const paint = ref<HTMLPreElement>()
const highlight = computed(() => value.value.length <= 48_000)


const tokens = computed(() => {
  if (!highlight.value) return []
  const code = value.value
  const result = props.language === 'xpath' ? highlightXPath(code) :
    props.language === 'typescript' ? highlightTypeScript(code) : highlightXml(code)
  // Keep the last editable line in the painted layer when it is empty.
  if (!code || code.endsWith('\n')) result.push({ text: '\u200b' })
  let offset = 0
  return result.flatMap(token => {
    const start = offset
    offset += token.text.length
    if (!props.marker || start >= props.marker.end || offset <= props.marker.start) return [token]
    const from = Math.max(0, props.marker.start - start)
    const to = Math.min(token.text.length, props.marker.end - start)
    return [
      { ...token, text: token.text.slice(0, from) },
      { ...token, text: token.text.slice(from, to), marked: true },
      { ...token, text: token.text.slice(to) },
    ].filter(part => part.text)
  })
})

function alignScroll() {
  if (!input.value || !paint.value) return
  paint.value.scrollTop = input.value.scrollTop
  paint.value.scrollLeft = input.value.scrollLeft
}

async function revealMarker() {
  const editor = input.value
  if (!editor) return
  const mark = paint.value?.querySelector('.marked')
  if (mark && paint.value) {
    const delta = mark.getBoundingClientRect().top - paint.value.getBoundingClientRect().top
    if (delta < 0 || delta > editor.clientHeight - 24) editor.scrollTop += delta - 28
  }
  editor.scrollIntoView({ block: 'nearest' })
  alignScroll()
}

defineExpose({ revealMarker })

watch(value, alignScroll, { flush: 'post' })
</script>

<template>
  <div class="code-editor" :class="{ highlighted: highlight }">
    <pre v-if="highlight" ref="paint" aria-hidden="true"><span
      v-for="(token, index) in tokens" :key="index" :class="[token.color, { marked: 'marked' in token }]"
    >{{ token.text }}</span></pre>
    <textarea ref="input" v-model="value" :rows="props.rows" :disabled="props.disabled"
      :aria-label="props.label" wrap="soft" spellcheck="false" autocapitalize="off" autocomplete="off"
      @scroll="alignScroll"></textarea>
  </div>
</template>

<style scoped>
.code-editor {
  position: relative;
  min-width: 0;
  border-radius: .3rem;
  background: var(--surface-code);
}

.code-editor pre, .code-editor textarea {
  box-sizing: border-box;
  display: block;
  width: 100%;
  margin: 0;
  padding: .65rem;
  border: 1px solid transparent;
  border-radius: inherit;
  background: transparent;
  color: var(--code-fg);
  font: .8rem/1.5 var(--vp-font-family-mono);
  font-variant-ligatures: none;
  tab-size: 4;
  white-space: pre-wrap;
  overflow-wrap: anywhere;
  overflow: auto;
  scrollbar-gutter: stable;
}

.code-editor pre {
  position: absolute;
  inset: 0;
  height: 100%;
  pointer-events: none;
  scrollbar-color: transparent transparent;
}

.code-editor textarea {
  position: relative;
  border-color: var(--border-2);
  resize: vertical;
  caret-color: var(--code-fg);
}

.highlighted textarea { color: transparent; }
.code-editor textarea::selection { background: var(--accent-subtle); color: var(--code-fg); }
.tag { color: var(--code-token-keyword); }
.attribute { color: var(--code-token-function); }
.string { color: var(--code-token-string); }
.comment { color: var(--code-token-comment); }
.punctuation { color: var(--code-token-punctuation); }
.entity { color: var(--code-token-constant); }
.marked { color: var(--code-fg); background: var(--accent-subtle); outline: 1px solid var(--accent); }

@media (forced-colors: active) {
  .code-editor pre { display: none; }
  .highlighted textarea { color: CanvasText; }
}
</style>
