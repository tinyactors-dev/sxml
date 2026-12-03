<script setup lang="ts">
import { ref } from 'vue'
import BookExercise from './BookExercise.vue'
import ResultViewer from './ResultViewer.vue'
import { xmlResult } from './result-data'
import { pointsXml, svgQuery, svgStylesheet } from './svg-playground'

const active = ref<'xquery' | 'xslt'>('xquery')
const xsltOpened = ref(false)
</script>

<template>
  <section class="svg-workspace" aria-label="Editable SVG examples">
    <div class="languages" role="group" aria-label="Choose an SVG transform language">
      <button type="button" :aria-pressed="active === 'xquery'" @click="active = 'xquery'">XQuery</button>
      <button type="button" :aria-pressed="active === 'xslt'" @click="xsltOpened = true; active = 'xslt'">XSLT</button>
    </div>
    <BookExercise v-show="active === 'xquery'" expanded
      :config="{ engine: 'xquery', inputXml: pointsXml, program: svgQuery, method: 'xml' }">
      <template #result="{ output }"><ResultViewer :result="xmlResult(output)" preferred="svg" /></template>
    </BookExercise>
    <BookExercise v-if="xsltOpened" v-show="active === 'xslt'" expanded :config="{ engine: 'xslt', inputXml: pointsXml, program: svgStylesheet }">
      <template #result="{ output }"><ResultViewer :result="xmlResult(output)" preferred="svg" /></template>
    </BookExercise>
  </section>
</template>

<style scoped>
.languages{display:flex;gap:.45rem;margin-top:1.15rem}
.languages button{padding:.35rem .85rem;border:1px solid var(--border-1);border-radius:.32rem;background:var(--surface-1);font-size:.9rem}
.languages button[aria-pressed=true]{border-color:var(--accent);color:var(--accent-fg);background:var(--accent-subtle)}
</style>
