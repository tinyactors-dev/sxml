<script setup lang="ts">
import { ref } from 'vue'

type Cell = { address: string; value: string; formula: string }
const props = defineProps<{ rows: { number: string; cells: Cell[] }[] }>()
const selected = ref(props.rows.flatMap(row => row.cells).find(cell => cell.formula))
const columns = ['A', 'B']

function xml(cell: Cell) {
  const value = cell.formula ? `<f>${cell.formula}</f><v>${cell.value}</v>` : `<v>${cell.value}</v>`
  return `<c r="${cell.address}">${value}</c>`
}
</script>

<template>
  <figure class="spreadsheet-diagram vp-raw" aria-label="Spreadsheet cells mapped to SpreadsheetML">
    <div class="sheet-demo">
      <div class="diagram-heading">Worksheet</div>
      <table aria-label="Example worksheet">
        <thead>
          <tr><th aria-label="Row number"></th><th v-for="column in columns" :key="column" scope="col">{{ column }}</th></tr>
        </thead>
        <tbody>
          <tr v-for="row in rows" :key="row.number">
            <th scope="row">{{ row.number }}</th>
            <td v-for="column in columns" :key="column">
              <template v-for="cell in row.cells.filter(cell => cell.address === column + row.number)" :key="cell.address">
                <button type="button" :aria-label="`Cell ${cell.address}, ${cell.value}`"
                  :aria-pressed="selected?.address === cell.address" @click="selected = cell">{{ cell.value }}</button>
              </template>
            </td>
          </tr>
        </tbody>
      </table>
      <div v-if="selected" class="formula-readout" aria-live="polite">
        <strong>{{ selected.address }}</strong> <code>{{ selected.formula ? '=' + selected.formula : selected.value }}</code>
      </div>
    </div>
    <div class="xml-demo">
      <div class="diagram-heading">SpreadsheetML</div>
      <pre tabindex="0" aria-label="Worksheet XML excerpt"><code>
        <span>{{ '&lt;sheetData&gt;' }}</span>
        <template v-for="row in rows" :key="row.number">
          <span>{{ `  &lt;row r="${row.number}"&gt;` }}</span>
          <span v-for="cell in row.cells" :key="cell.address"
            :class="{ 'active-xml': selected?.address === cell.address }">{{ '    ' + xml(cell) }}</span>
          <span>{{ '  &lt;/row&gt;' }}</span>
        </template>
        <span>{{ '&lt;/sheetData&gt;' }}</span>
      </code></pre>
    </div>
  </figure>
</template>

<style scoped>
.spreadsheet-diagram {
  display: grid;
  grid-template-columns: minmax(8rem, 1fr) minmax(0, 2.4fr);
  margin: 1.25rem 0;
  border: 1px solid var(--border-2);
  border-radius: .5rem;
  overflow: hidden;
  background: var(--surface-1);
}
.sheet-demo { padding: .75rem; }
.diagram-heading { margin-bottom: .55rem; font-size: .85rem; font-weight: 600; }
.sheet-demo table {
  display: table;
  width: 100%;
  margin: 0;
  table-layout: fixed;
  border-collapse: collapse;
  text-align: center;
}
.sheet-demo th, .sheet-demo td { padding: 0; border: 1px solid var(--border-1); }
.sheet-demo th { background: var(--surface-2); font-size: .75rem; color: var(--vp-c-text-2); }
.sheet-demo tr > :first-child { width: 1.75rem; }
.sheet-demo button { display: block; width: 100%; min-height: 2rem; padding: .25rem 0; }
.sheet-demo button[aria-pressed="true"], .active-xml {
  background: var(--accent-subtle);
  color: var(--accent-fg);
}
.sheet-demo button:focus-visible, .xml-demo pre:focus-visible {
  outline: 2px solid var(--accent);
  outline-offset: -2px;
}
.formula-readout { margin-top: .55rem; font-size: .8rem; }
.formula-readout strong { color: var(--accent-fg); margin-right: .25rem; }
.xml-demo { padding: .75rem 0; border-left: 1px solid var(--border-1); background: var(--surface-code); }
.xml-demo .diagram-heading { padding: 0 .75rem; }
.xml-demo pre {
  margin: 0;
  overflow-x: auto;
  color: var(--code-fg);
  font: .79rem/1.55 var(--vp-font-family-mono);
  white-space: normal;
}
.xml-demo span { display: block; padding: 0 .75rem; min-width: max-content; white-space: pre; }
@media (max-width: 650px) {
  .spreadsheet-diagram { grid-template-columns: minmax(0, 1fr); }
  .xml-demo { border-left: 0; border-top: 1px solid var(--border-1); }
}
</style>
