<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { highlightXPath, type CodeColor, type CodeToken } from './highlight-xpath'

const props = defineProps<{ rows: number; disabled: boolean; label?: string; language?: 'xpath' }>()
const value = defineModel<string>({ required: true })
const input = ref<HTMLTextAreaElement>()
const paint = ref<HTMLPreElement>()
const highlight = computed(() => value.value.length <= 48_000)


const tokens = computed(() => {
  if (!highlight.value) return []
  const code = value.value
  const result = props.language === 'xpath' ? highlightXPath(code) : highlightXml(code)
  // Keep the last editable line in the painted layer when it is empty.
  if (!code || code.endsWith('\n')) result.push({ text: '\u200b' })
  return result
})

function highlightXml(xml: string): CodeToken[] {
  const markup = /<!--[\s\S]*?(?:-->|$)|<!\[CDATA\[[\s\S]*?(?:\]\]>|$)|<\?[\s\S]*?(?:\?>|$)|<![A-Za-z]+|<\/?[^\s<>=/"'?]+|&[^\s<&;]+;/g
  const attributes = /\s+|\/?>|"[^"]*(?:"|$)|'[^']*(?:'|$)|[^\s<>=/"'?]+|[=/?]/gy
  const result: CodeToken[] = []
  let cursor = 0
  let match: RegExpExecArray | null

  while ((match = markup.exec(xml))) {
    const text = match[0]
    if (match.index > cursor) result.push({ text: xml.slice(cursor, match.index) })
    cursor = markup.lastIndex

    if (text.startsWith('<!--') || text.startsWith('<?')) {
      result.push({ text, color: 'comment' })
    } else if (text.startsWith('<![')) {
      result.push({ text, color: 'string' })
    } else if (text.startsWith('&')) {
      result.push({ text, color: 'entity' })
    } else {
      result.push({ text, color: 'tag' })
      attributes.lastIndex = cursor
      let attribute: RegExpExecArray | null
      while ((attribute = attributes.exec(xml))) {
        const text = attribute[0]
        cursor = attributes.lastIndex
        let color: CodeColor | undefined
        if (text.startsWith('"') || text.startsWith("'")) color = 'string'
        else if (/^[=/>?]/.test(text)) color = 'punctuation'
        else if (!/^\s/.test(text)) color = 'attribute'
        result.push({ text, color })
        if (text.endsWith('>') && color === 'punctuation') break
      }
      markup.lastIndex = cursor
    }
  }

  if (cursor < xml.length) result.push({ text: xml.slice(cursor) })
  return result
}

function alignScroll() {
  if (!input.value || !paint.value) return
  paint.value.scrollTop = input.value.scrollTop
  paint.value.scrollLeft = input.value.scrollLeft
}

watch(value, alignScroll, { flush: 'post' })
</script>

<template>
  <div class="code-editor" :class="{ highlighted: highlight }">
    <pre v-if="highlight" ref="paint" aria-hidden="true"><span
      v-for="(token, index) in tokens" :key="index" :class="token.color"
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

@media (forced-colors: active) {
  .code-editor pre { display: none; }
  .highlighted textarea { color: CanvasText; }
}
</style>
