<script setup lang="ts">
import { onMounted, onUnmounted, ref, useId } from 'vue'
import glossary from '../../guide/glossary-data.json'

const props = defineProps<{ termId: string }>()
const term = glossary.find(entry => entry.id === props.termId)
if (!term) throw new Error('Unknown glossary term ' + props.termId)

const id = 'glossary-' + useId()
const supported = ref(false)
const expanded = ref(false)
const trigger = ref<HTMLButtonElement>()
const panel = ref<HTMLElement>()

onMounted(() => { supported.value = typeof HTMLElement.prototype.showPopover === 'function' })

function position() {
  if (!trigger.value || !panel.value) return
  const anchor = trigger.value.getBoundingClientRect()
  const { width, height } = panel.value.getBoundingClientRect()
  const gutter = 12
  const gap = 8
  const below = anchor.bottom + gap
  const targetTop = below + height > window.innerHeight - gutter ? anchor.top - gap - height : below
  panel.value.style.left = Math.max(gutter, Math.min(anchor.left, window.innerWidth - width - gutter)) + 'px'
  panel.value.style.top = Math.max(gutter, Math.min(targetTop, window.innerHeight - height - gutter)) + 'px'
}

function stopPositioning() {
  window.removeEventListener('resize', position)
  window.removeEventListener('scroll', position, true)
}

function onToggle(event: ToggleEvent) {
  expanded.value = event.newState === 'open'
  if (expanded.value) {
    position()
    window.addEventListener('resize', position)
    window.addEventListener('scroll', position, true)
  } else {
    stopPositioning()
  }
}

onUnmounted(stopPositioning)
</script>

<template>
  <span class="glossary-term">
    <button v-if="supported" ref="trigger" class="glossary-trigger" type="button" :popovertarget="id"
      aria-haspopup="dialog" :aria-expanded="expanded" :aria-controls="id"><slot /></button>
    <a v-else class="glossary-trigger" :href="'/guide/glossary#' + termId"><slot /></a>
    <span v-if="supported" :id="id" ref="panel" class="glossary-panel" popover role="dialog"
      :aria-labelledby="id + '-name'" @toggle="onToggle">
      <span class="glossary-panel-header">
        <strong :id="id + '-name'">{{ term.name }}</strong>
        <button type="button" class="glossary-close" :popovertarget="id" popovertargetaction="hide"
          aria-label="Close definition">×</button>
      </span>
      <span v-if="term.expansion" class="glossary-expansion">{{ term.expansion }}</span>
      <span class="glossary-definition">{{ term.definition }}</span>
      <a :href="term.guide" class="glossary-guide" @click="panel?.hidePopover()">Read the related guide <span aria-hidden="true">→</span></a>
    </span>
  </span>
</template>

<style scoped>
.glossary-term :is(button, a).glossary-trigger {
  padding: 0;
  color: inherit;
  font: inherit;
  text-decoration: underline dotted var(--accent-fg, var(--vp-c-brand-1));
  text-underline-offset: .23em;
  cursor: pointer;
}
.glossary-term :is(button, a).glossary-trigger:hover,
.glossary-term .glossary-trigger[aria-expanded="true"] { color: var(--vp-c-brand-1); }
.glossary-term :is(button, a):focus-visible {
  outline: 2px solid var(--vp-c-brand-1);
  outline-offset: 3px;
}
.glossary-panel {
  position: fixed;
  inset: auto;
  margin: 0;
  box-sizing: border-box;
  width: min(23rem, calc(100vw - 24px));
  max-height: calc(100vh - 24px);
  overflow: auto;
  padding: .85rem 1rem 1rem;
  color: var(--vp-c-text-1);
  background: var(--vp-c-bg-elv);
  border: 1px solid var(--border-2, var(--vp-c-divider));
  border-top: 2px solid var(--vp-c-brand-1);
  box-shadow: var(--vp-shadow-3);
  font-size: .94rem;
  line-height: 1.5;
}
.glossary-panel-header { display: flex; justify-content: space-between; align-items: baseline; gap: .75rem; }
.glossary-panel-header strong { font-size: 1.05rem; }
.glossary-close { min-width: 32px; min-height: 32px; font-size: 1.3rem; line-height: 1; }
.glossary-expansion, .glossary-definition, .glossary-guide { display: block; }
.glossary-expansion { color: var(--vp-c-text-2); font-size: .85rem; }
.glossary-definition { margin-top: .55rem; }
.glossary-guide { margin-top: .65rem; }
</style>
