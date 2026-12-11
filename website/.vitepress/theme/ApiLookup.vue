<script setup lang="ts">
import { computed, onMounted, ref } from 'vue'

interface Entry {
  name: string
  kind: string
  url: string
}

const props = defineProps<{ language: 'c' | 'javascript' | 'swift' | 'kotlin' }>()
const needle = ref('')
const inventory = ref<Entry[]>([])
const failed = ref(false)

onMounted(async () => {
  try {
    const response = await fetch('/api/lookup-' + props.language + '.json')
    if (!response.ok) throw new Error('API lookup unavailable')
    inventory.value = await response.json() as Entry[]
  } catch {
    failed.value = true
  }
})

const results = computed(() => {
  const name = needle.value.trim().toLowerCase()
  if (!name) return []
  return inventory.value
    .filter(entry => entry.name.toLowerCase().includes(name))
    .sort((left, right) => {
      const rank = (entry: Entry) => {
        const candidate = entry.name.toLowerCase()
        if (candidate === name) return 0
        if (candidate.startsWith(name)) return 1
        return 2
      }
      return rank(left) - rank(right)
    })
})
</script>

<template>
  <div class="api-lookup">
    <label :for="'api-lookup-' + language">Find a function or type</label>
    <input :id="'api-lookup-' + language" v-model="needle" type="search"
      :placeholder="language === 'c' ? 'e.g. sxml_storage_reader_poll' : 'e.g. Processor.compileQuery'"
      autocomplete="off" spellcheck="false">
    <p v-if="failed" role="status">Search is unavailable. Use the reference sections below.</p>
    <template v-else-if="needle.trim()">
      <p role="status">{{ results.length }} {{ results.length === 1 ? 'match' : 'matches' }}<template v-if="results.length > 12"> · showing 12</template></p>
      <ul v-if="results.length">
        <li v-for="entry in results.slice(0, 12)" :key="entry.name">
          <a :href="entry.url"><code>{{ entry.name }}</code></a>
          <span>{{ entry.kind }}</span>
        </li>
      </ul>
    </template>
  </div>
</template>

<style scoped>
.api-lookup {
  margin: 24px 0;
  padding: 16px;
  background: var(--vp-c-bg-soft);
  border: 1px solid var(--vp-c-divider);
}
.api-lookup label { display: block; font-weight: 600; }
.api-lookup input {
  width: 100%;
  margin-top: 8px;
  padding: 8px 10px;
  background: var(--vp-c-bg);
  border: 1px solid var(--vp-c-divider);
}
.api-lookup input:focus-visible { outline: 2px solid var(--vp-c-brand-1); }
.api-lookup p { margin: 8px 0 0; font-size: .9rem; }
.api-lookup ul { margin-bottom: 0; }
.api-lookup li span { margin-inline-start: .6em; color: var(--vp-c-text-2); font-size: .9em; }
</style>
