const variant = new URL(location.href).searchParams.get('variant') === 'one-off' ? 'one-off' : 'base'
const { calculate, inputs, outputs, columns } = await import(`./${variant}/compiled.js`)
const form = document.querySelector('form')
const summaryList = document.querySelector('dl')
const head = document.querySelector('thead tr')
const body = document.querySelector('tbody')
const status = document.querySelector('#status')
const money = new Intl.NumberFormat('en-US', { style: 'currency', currency: 'USD' })
const fields = new Map()

function node(tag, text, parent) {
  const element = document.createElement(tag)
  if (text !== undefined) element.textContent = text
  parent.append(element)
  return element
}

for (const field of inputs) {
  const row = node('label', undefined, form)
  node('span', field.label, row)
  const input = node('input', undefined, row)
  input.type = 'number'
  input.name = field.key
  input.required = true
  input.min = String(field.minimum)
  input.max = String(field.maximum)
  input.step = String(field.step)
  input.value = String(field.defaultValue)
  fields.set(field.key, input)
}
for (const column of columns) {
  const cell = node('th', column.label, head)
  cell.scope = 'col'
}

function refresh() {
  if (!form.checkValidity()) {
    status.textContent = 'Enter a valid value in each field to recalculate.'
    return
  }
  const values = Object.fromEntries(Array.from(fields, ([key, input]) => [key, input.valueAsNumber]))
  try {
    const { summary, schedule } = calculate(values)
    summaryList.replaceChildren()
    for (const output of outputs) {
      const group = node('div', undefined, summaryList)
      node('dt', output.label, group)
      node('dd', output.key === 'payoffMonth' ? String(summary[output.key]) : money.format(summary[output.key]), group)
    }
    const rows = document.createDocumentFragment()
    for (const row of schedule) {
      const line = node('tr', undefined, rows)
      for (const column of columns) {
        node('td', column.key === 'month' ? String(row[column.key]) : money.format(row[column.key]), line)
      }
    }
    body.replaceChildren(rows)
    status.textContent = ''
  } catch (error) {
    status.textContent = error.message
  }
}

if (variant === 'one-off') {
  document.querySelector('#variant').textContent = 'Original workbook'
  document.querySelector('#variant').href = './calculator.html'
  document.querySelector('#download').href = './loan-one-off.xlsx'
}
form.addEventListener('submit', event => event.preventDefault())
form.addEventListener('input', refresh)
refresh()
