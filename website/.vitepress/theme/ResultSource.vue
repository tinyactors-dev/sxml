<script setup lang="ts">
import { computed, nextTick, ref, watch } from 'vue'
import { highlightXPath, type CodeToken } from './highlight-xpath'
import { highlightTypeScript, highlightXml } from './highlight-source'
import type { ResultDocument } from './result-data'

const props = defineProps<{ document: ResultDocument }>()
const emit = defineEmits<{ annotation: [id: string] }>()
const code = ref<HTMLElement>()
const annotations = computed(() => new Map(props.document.annotations?.map(annotation => [
  props.document.text.slice(0, annotation.offset).split('\n').length - 1, annotation,
])))
const lines = computed(() => {
  const { text, language, highlight } = props.document
  const tokenizer = language === 'xml' ? highlightXml : language === 'typescript' ? highlightTypeScript
    : language === 'xquery' ? highlightXPath : undefined
  const tokens: CodeToken[] = tokenizer && text.length <= 60_000 ? tokenizer(text) : [{ text }]
  type Segment = CodeToken & { marked?: boolean }
  const lines: Segment[][] = [[]]
  let offset = 0
  for (const token of tokens) {
    const pieces = token.text.split('\n')
    for (const [index, piece] of pieces.entries()) {
      if (index) {
        lines.push([])
        offset++
      }
      const end = offset + piece.length
      const line = lines.at(-1)!
      if (highlight && highlight.start < end && highlight.end > offset) {
        const start = Math.max(0, highlight.start - offset)
        const finish = Math.min(piece.length, highlight.end - offset)
        if (start) line.push({ text: piece.slice(0, start), color: token.color })
        line.push({ text: piece.slice(start, finish), color: token.color, marked: true })
        if (finish < piece.length) line.push({ text: piece.slice(finish), color: token.color })
      } else if (piece) {
        line.push({ text: piece, color: token.color })
      }
      offset = end
    }
  }
  return lines.map(segments => ({
    segments,
    tone: language === 'diff' ? segments[0]?.text[0] : undefined,
  }))
})

watch(() => props.document.highlight, async span => {
  if (!span) return
  await nextTick()
  const pane = code.value
  const match = pane?.querySelector('mark')
  if (pane && match) {
    const delta = match.getBoundingClientRect().top - pane.getBoundingClientRect().top
    if (delta < 0 || delta > pane.clientHeight - 28) pane.scrollTop += delta - 28
  }
}, { immediate: true })
</script>

<template>
  <div ref="code" class="source-scroll" tabindex="0" :aria-label="document.name">
    <pre class="source-code"><code><span v-for="(line, index) in lines" :key="index" class="source-line"
      :class="{ added: line.tone === '+', removed: line.tone === '-', hunk: line.tone === '@' }"><button
      v-if="annotations.has(index)" type="button" class="line-number annotated"
      :aria-label="annotations.get(index)?.label" @click="emit('annotation', annotations.get(index)!.id)">{{ index + 1 }}</button><span
      v-else class="line-number" aria-hidden="true">{{ index + 1 }}</span><span class="line-content"><template
      v-for="(token, part) in line.segments" :key="part"><mark v-if="token.marked"
      :class="token.color">{{ token.text }}</mark><span v-else :class="token.color">{{ token.text }}</span></template>{{ '\n' }}</span></span></code></pre>
  </div>
</template>

<style scoped>
.source-scroll { overflow: auto; max-height: 31rem; min-width: 0; background: var(--surface-code); }
.source-code { min-width: max-content; margin: 0; padding: .6rem 0; background: transparent; }
.source-code code { padding: 0; background: transparent; color: var(--code-fg); font: .8rem/1.55 var(--vp-font-family-mono); }
.source-line { display: flex; min-height: 1.55em; }
.line-number { flex: 0 0 3.2em; text-align: right; padding-right: .9em; color: var(--fg-2); user-select: none; }
.line-number.annotated { color: var(--accent-fg); text-decoration: underline; cursor: pointer; }
.line-content { padding-right: 1rem; }
.tag { color: var(--code-token-keyword); }.attribute { color: var(--code-token-function); }
.string { color: var(--code-token-string); }.comment { color: var(--code-token-comment); }
.punctuation { color: var(--code-token-punctuation); }.entity { color: var(--code-token-constant); }
mark { color: var(--fg-1); background: var(--accent-subtle); outline: 1px solid var(--accent); }
.added { background: var(--accent-subtle); }.removed { background: var(--vp-c-danger-soft); }
.hunk { color: var(--fg-2); }
</style>
