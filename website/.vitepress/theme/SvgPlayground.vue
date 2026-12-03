<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref } from 'vue'
import CodeEditor from './CodeEditor.vue'
import ResultSource from './ResultSource.vue'
import { exerciseRuntime } from './book-exercise-runtime'
import type { ExerciseMessage } from './book-exercise.worker'
import { artworks, artInput, palettes } from './svg-artworks'

const active = ref(0)
const artwork = computed(() => artworks[active.value])
const palette = ref<number>(artworks[0].palette)
const amount = ref<number>(artworks[0].count)
const phase = ref(0)
const program = ref<string>(artworks[0].program)
const source = ref(artInput(amount.value, phase.value, palettes[palette.value]))
const raw = ref('')
const error = ref('')
const busy = ref(false)
const loaded = ref(false)
const tab = ref<'art' | 'program' | 'xml' | 'svg'>('art')
const interactive = ref(false)
const copied = ref(false)
let worker: Worker | undefined
let timer: ReturnType<typeof setTimeout> | undefined

function stop() {
  clearTimeout(timer)
  worker?.terminate()
  worker = undefined
  busy.value = false
}

async function draw() {
  if (busy.value || !program.value.trim()) return
  const job = {
    engine: artwork.value.engine, program: program.value, source: source.value,
    method: 'xml', resources: {},
  } as const
  busy.value = true
  error.value = ''
  interactive.value = false
  timer = setTimeout(() => {
    stop()
    error.value = 'Drawing took too long. Try fewer marks or reset the example.'
  }, 20_000)
  let target = worker
  try {
    if (!target) {
      target = new Worker(new URL('./book-exercise.worker.ts', import.meta.url), { type: 'module' })
      worker = target
      target.onmessage = ({ data }) => {
        if (worker !== target) return
        clearTimeout(timer)
        busy.value = false
        error.value = data.error || data.startupError || ''
        if (data.startupError) stop()
        else if (data.output !== undefined) {
          raw.value = data.output
          copied.value = false
        }
      }
      target.onerror = () => {
        if (worker !== target) return
        stop()
        error.value = 'The drawing engine stopped. Try drawing again.'
      }
      const runtime = await exerciseRuntime()
      if (worker !== target) return
      target.postMessage({ kind: 'warm', runtime } satisfies ExerciseMessage)
    }
    target.postMessage({ kind: 'run', job } satisfies ExerciseMessage)
  } catch (problem) {
    if (worker !== target) return
    stop()
    error.value = problem instanceof Error ? problem.message : String(problem)
  }
}

function choose(index: number) {
  if (busy.value) stop()
  active.value = index
  palette.value = artwork.value.palette
  amount.value = artwork.value.count
  phase.value = 0
  program.value = artwork.value.program
  source.value = artInput(amount.value, phase.value, palettes[palette.value])
  raw.value = ''
  tab.value = 'art'
  void draw()
}

function change(field: 'count' | 'phase' | 'palette', value: number) {
  const xml = new DOMParser().parseFromString(source.value, 'application/xml')
  const root = xml.documentElement
  const colors = root.querySelector('palette')
  if (root.tagName !== 'art' || !colors || xml.querySelector('parsererror')) {
    error.value = 'Fix the input XML or reset the example to use these controls.'
    return
  }
  if (field === 'palette') {
    palette.value = value
    const { ink, first, second, third } = palettes[value]
    for (const [name, color] of Object.entries({ ink, first, second, third })) colors.setAttribute(name, color)
  } else {
    if (field === 'count') amount.value = value
    else phase.value = value
    root.setAttribute(field, String(value))
  }
  source.value = new XMLSerializer().serializeToString(root).replace(/><palette/, '>\n  <palette').replace(/\/><\/art>/, '/>\n</art>')
  tab.value = 'art'
  void draw()
}

const svg = computed(() => {
  if (!loaded.value || !raw.value || raw.value.endsWith('\n… (output truncated)')) return
  const parsed = new DOMParser().parseFromString(raw.value, 'image/svg+xml')
  const root = parsed.documentElement
  if (root.localName !== 'svg' || root.namespaceURI !== 'http://www.w3.org/2000/svg' || parsed.querySelector('parsererror')) return
  return {
    markup: new XMLSerializer().serializeToString(root),
    label: root.querySelector('title')?.textContent?.trim() || 'Generated artwork',
    scripted: root.getElementsByTagNameNS(root.namespaceURI, 'script').length > 0,
  }
})
const image = computed(() => svg.value ? 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(svg.value.markup) : '')
const frame = computed(() => {
  if (!interactive.value || !svg.value?.scripted) return ''
  // The frame has an opaque origin, with a policy that blocks remote subresources.
  const xml = JSON.stringify(svg.value.markup).replace(/</g, '\\u003c')
  return `<!doctype html><meta charset="utf-8">
  <meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'">
  <style>html,body{margin:0;width:100%;height:100%;overflow:hidden}svg{display:block;width:100%;height:100%;}</style>
  <body>
  <script>
    const xml = new DOMParser().parseFromString(${xml}, 'image/svg+xml');
    const artwork = document.importNode(xml.documentElement, true);
    const scripts = Array.from(artwork.getElementsByTagNameNS(artwork.namespaceURI, 'script'));
    scripts.forEach(script => script.remove());
    document.body.append(artwork);
    scripts.forEach(source => {
      const script = document.createElementNS(artwork.namespaceURI, 'script');
      script.textContent = source.textContent;
      artwork.append(script);
    });
  <\/script>`
})

async function copy() {
  try {
    await navigator.clipboard.writeText(raw.value)
    copied.value = true
  } catch {
    copied.value = false
  }
}

onMounted(() => {
  loaded.value = true
  void draw()
})
onUnmounted(stop)
</script>

<template>
  <section class="studio" aria-label="SVG art studio">
    <div class="exhibits" role="group" aria-label="Choose an artwork">
      <button v-for="(item, index) in artworks" :key="item.name" type="button" :aria-pressed="active === index"
        @click="choose(index)">{{ item.name }}</button>
    </div>
    <div class="workspace">
      <div class="stage">
        <div class="tabs" role="group" aria-label="Studio views">
          <button type="button" :aria-pressed="tab === 'art'" @click="tab = 'art'">Artwork</button>
          <button type="button" :aria-pressed="tab === 'program'" @click="tab = 'program'">Edit {{ artwork.engine === 'xslt' ? 'XSLT' : 'XQuery' }}</button>
          <button type="button" :aria-pressed="tab === 'xml'" @click="tab = 'xml'">Edit XML</button>
          <button type="button" :disabled="!raw" :aria-pressed="tab === 'svg'" @click="tab = 'svg'">Generated SVG</button>
        </div>
        <div v-if="tab === 'art'" class="canvas">
          <iframe v-if="frame" :srcdoc="frame" sandbox="allow-scripts" :title="svg?.label + ' interactive artwork'" referrerpolicy="no-referrer" />
          <img v-else-if="svg" :src="image" :alt="svg.label" />
          <p v-else-if="busy" role="status">Drawing…</p>
          <p v-else-if="raw">The program must return an SVG element to display artwork.</p>
        </div>
        <div v-else-if="tab === 'program' || tab === 'xml'" class="editor" @keydown.ctrl.enter.prevent="draw" @keydown.meta.enter.prevent="draw">
          <CodeEditor v-if="tab === 'program'" key="program" v-model="program" :language="artwork.engine === 'xquery' ? 'xpath' : undefined"
            :rows="19" :disabled="busy" :label="artwork.engine === 'xslt' ? 'Editable XSLT' : 'Editable XQuery'" />
          <CodeEditor v-else key="xml" v-model="source" :rows="12" :disabled="busy" label="Input XML" />
        </div>
        <div v-else class="editor">
          <button type="button" class="copy" @click="copy">{{ copied ? 'Copied' : 'Copy SVG' }}</button>
          <ResultSource :document="{ name: 'artwork.svg', text: raw, language: 'xml' }" />
        </div>
      </div>
      <div class="controls">
        <h2>{{ artwork.name }}</h2>
        <p>{{ artwork.hint }}</p>
        <div class="control-group" role="group" :aria-label="artwork.control">
          <strong>{{ artwork.control }}</strong>
          <div class="buttons">
            <button v-for="n in artwork.amounts" :key="n" type="button" :disabled="busy" :aria-pressed="amount === n"
              @click="change('count', n)">{{ n }}</button>
          </div>
        </div>
        <div class="control-group" role="group" aria-label="Color palette">
          <strong>Palette</strong>
          <div class="buttons">
            <button v-for="(color, index) in palettes" :key="color.name" type="button" :disabled="busy" :aria-pressed="palette === index"
              @click="change('palette', index)"><span class="swatch" aria-hidden="true" :style="{ background: color.second }" />{{ color.name }}</button>
          </div>
        </div>
        <div class="buttons">
          <button type="button" :disabled="busy" @click="change('phase', (phase + 31) % 360)">Shift phase</button>
          <button type="button" @click="choose(active)">Reset</button>
        </div>
        <div class="buttons actions">
          <button v-if="busy" type="button" @click="stop">Stop</button>
          <button v-else type="button" class="draw" @click="tab = 'art'; draw()">Draw artwork</button>
          <button v-if="svg?.scripted && !busy" type="button" :aria-pressed="interactive" @click="tab = 'art'; interactive = !interactive">
            {{ interactive ? 'Disable SVG scripts' : 'Enable SVG scripts' }}
          </button>
        </div>
        <p v-if="busy" role="status">Running {{ artwork.engine === 'xslt' ? 'XSLT' : 'XQuery' }}…</p>
        <p v-if="error" role="alert" class="error">{{ error }}</p>
      </div>
    </div>
  </section>
</template>

<style scoped>
.studio{margin:1.55rem 0 2rem;min-width:0}
.exhibits,.tabs,.buttons{display:flex;flex-wrap:wrap;gap:.45rem}
.exhibits{margin-bottom:.8rem}
.studio button{padding:.35rem .7rem;border:1px solid var(--border-1);border-radius:.32rem;background:var(--surface-1);font-size:.87rem;line-height:1.5}
.studio button[aria-pressed=true]{border-color:var(--accent);color:var(--accent-fg);background:var(--accent-subtle)}
.studio button:disabled{opacity:.5}
.workspace{display:grid;grid-template-columns:minmax(0,2.4fr) minmax(14rem,1fr);gap:.9rem;align-items:start}
.stage,.controls{min-width:0;border:1px solid var(--border-1);background:var(--surface-1);border-radius:.65rem;overflow:hidden}
.tabs{padding:.55rem;border-bottom:1px solid var(--border-1)}
.canvas{aspect-ratio:720/460;background:#160f2d;color:white;display:grid;place-items:center}
.canvas img,.canvas iframe{display:block;width:100%;height:100%;border:0}
.editor{min-width:0;padding:.65rem}.editor .copy{margin-bottom:.5rem}
.controls{padding:.85rem;display:grid;gap:.8rem}
.controls h2{padding:0;margin:0;border:0;font:650 1.15rem var(--vp-font-family-base);letter-spacing:0}
.controls p{margin:0;color:var(--fg-2);font-size:.88rem;line-height:1.45;overflow-wrap:anywhere}
.control-group{display:grid;gap:.28rem}.control-group strong{font-size:.79rem}
.swatch{display:inline-block;width:.62rem;height:.62rem;border-radius:50%;margin-right:.3rem}
.studio .draw{background:var(--vp-c-brand-1);color:var(--bg-app);font-weight:650}
.controls .error{color:var(--vp-c-danger-1)}
@media(max-width:730px){.workspace{grid-template-columns:minmax(0,1fr)}}
</style>
