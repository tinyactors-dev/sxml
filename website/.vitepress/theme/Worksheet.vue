<script setup lang="ts">
import { computed, ref } from 'vue'
import rows from '../../book/worksheet.json'

type Cell = {
  address: string
  value: string | number | null
  formula: string | null
}

const props = defineProps<{ formulaView?: boolean }>()
const showFormulas = ref(props.formulaView ?? false)
const selected = ref('D11')
const cells = new Map<string, Cell>(rows.flatMap(row => row.cells.map(cell => [cell.address, cell] as const)))
const active = computed(() => cells.get(selected.value))
const columns = ['A', 'B', 'C', 'D', 'E']
const numberFormat = new Intl.NumberFormat('en-US', { maximumFractionDigits: 2 })

function displayValue(cell: Cell): string {
  return typeof cell.value === 'number' ? numberFormat.format(cell.value) : (cell.value ?? '')
}

function displayCell(cell: Cell): string {
  return showFormulas.value && cell.formula ? '=' + cell.formula : displayValue(cell)
}
</script>

<template>
  <figure class="worksheet" aria-label="Loan worksheet excerpt">
    <figcaption class="worksheet-toolbar">
      <span class="worksheet-title">Loan <small>Worksheet excerpt</small></span>
      <button
        type="button"
        class="formula-toggle"
        :aria-pressed="showFormulas"
        @click="showFormulas = !showFormulas"
      >Show formulas</button>
    </figcaption>

    <div class="formula-bar" aria-live="polite">
      <span class="cell-address" aria-label="Selected cell">{{ selected }}</span>
      <span class="formula-symbol" aria-hidden="true">ƒx</span>
      <span class="formula-expression">
        {{ active?.formula ? '=' + active.formula : active ? displayValue(active) : '' }}
      </span>
    </div>

    <div class="worksheet-scroll" role="region" aria-label="Loan worksheet cells" tabindex="0">
      <table class="worksheet-grid" aria-label="Cells from the Loan worksheet">
        <colgroup>
          <col class="row-number-column">
          <col v-for="column in columns" :key="column" :class="{ 'label-column': column === 'A' }">
        </colgroup>
        <thead>
          <tr><th aria-label="Row number"></th><th v-for="column in columns" :key="column" scope="col">{{ column }}</th></tr>
        </thead>
        <tbody>
          <template v-for="(row, index) in rows" :key="row.number">
            <tr v-if="index > 0 && row.number > rows[index - 1].number + 1" class="skipped-rows">
              <td aria-hidden="true">⋯</td>
              <td colspan="5">Rows {{ rows[index - 1].number + 1 }}–{{ row.number - 1 }} omitted</td>
            </tr>
            <tr :class="{ 'schedule-labels': row.number === 10 }">
              <th scope="row">{{ row.number }}</th>
              <td v-for="cell in row.cells" :key="cell.address" :class="{ 'selected-cell': selected === cell.address }">
                <button
                  v-if="cell.value !== null || cell.formula"
                  type="button"
                  class="sheet-cell"
                  :class="{ numeric: typeof cell.value === 'number', 'formula-cell': showFormulas && cell.formula }"
                  :data-cell="cell.address"
                  :aria-label="cell.address + ' ' + displayCell(cell)"
                  :aria-pressed="selected === cell.address"
                  @click="selected = cell.address"
                >{{ displayCell(cell) }}</button>
              </td>
            </tr>
          </template>
        </tbody>
      </table>
    </div>
  </figure>
</template>

<style scoped>
.worksheet {
  margin: 1.5rem 0;
  overflow: hidden;
  border: 1px solid var(--border-2);
  border-radius: .5rem;
  background: var(--surface-1);
}
.worksheet-toolbar {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: space-between;
  gap: .5rem;
  padding: .65rem .8rem;
  border-bottom: 1px solid var(--border-1);
}
.worksheet-title {
  font-weight: 600;
}
.worksheet-title small {
  margin-left: .5rem;
  color: var(--vp-c-text-2);
  font-size: .78rem;
  font-weight: 400;
}
.formula-toggle {
  min-height: 2rem;
  padding: 0 .65rem;
  border: 1px solid var(--border-2);
  border-radius: .3rem;
  background: var(--surface-2);
  color: var(--vp-c-text-1);
  font-size: .8rem;
  font-weight: 600;
}
.formula-toggle[aria-pressed="true"],
.worksheet .selected-cell {
  background: var(--accent-subtle);
  color: var(--accent-fg);
}
.formula-bar {
  display: flex;
  align-items: baseline;
  gap: .65rem;
  min-height: 2.4rem;
  padding: .35rem .8rem;
  font: .8rem/1.6 var(--vp-font-family-mono);
}
.cell-address {
  min-width: 3em;
  color: var(--accent-fg);
  font-weight: 600;
}
.formula-symbol {
  color: var(--vp-c-text-2);
}
.formula-expression {
  min-width: 0;
  overflow-wrap: anywhere;
}
.worksheet-scroll {
  max-width: 100%;
  overflow-x: auto;
  border-top: 1px solid var(--border-1);
}
.worksheet .worksheet-grid {
  display: table;
  width: 100%;
  min-width: 34rem;
  table-layout: fixed;
  border-collapse: separate;
  border-spacing: 0;
  margin: 0;
  font-size: .8rem;
  line-height: 1.45;
}
.row-number-column { width: 2.6rem; }
.label-column { width: 24%; }
.worksheet .worksheet-grid tr { background: var(--surface-1); }
.worksheet .worksheet-grid td,
.worksheet .worksheet-grid th {
  padding: 0;
  border: 0;
  border-right: 1px solid var(--border-1);
  border-bottom: 1px solid var(--border-1);
}
.worksheet .worksheet-grid tr > :last-child { border-right: 0; }
.worksheet .worksheet-grid tbody tr:last-child > * { border-bottom: 0; }
.worksheet .worksheet-grid th,
.worksheet .worksheet-grid .skipped-rows td {
  padding: .28rem .45rem;
  background: var(--surface-2);
  color: var(--vp-c-text-2);
  text-align: center;
}
.worksheet .worksheet-grid tr > :first-child {
  position: sticky;
  left: 0;
  z-index: 1;
}
.worksheet .schedule-labels .sheet-cell { font-weight: 600; }
.sheet-cell {
  display: block;
  width: 100%;
  min-height: 2.15rem;
  padding: .35rem .48rem;
  overflow-wrap: anywhere;
  text-align: left;
  font-variant-numeric: tabular-nums;
}
.sheet-cell.numeric { text-align: right; }
.sheet-cell.formula-cell {
  overflow: hidden;
  font-family: var(--vp-font-family-mono);
  font-size: .73rem;
  text-align: left;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.selected-cell .sheet-cell { box-shadow: inset 0 0 0 1px var(--accent); }
.formula-toggle:focus-visible,
.sheet-cell:focus-visible,
.worksheet-scroll:focus-visible {
  outline: 2px solid var(--accent);
  outline-offset: -2px;
}
</style>
