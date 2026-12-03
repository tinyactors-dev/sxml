const variant = new URL(location.href).searchParams.get('variant') === 'one-off' ? 'one-off' : 'base'
const { calculate, inputs, outputs, columns } = await import(`./${variant}/compiled.js`)
const form = document.querySelector('form')
const summaryList = document.querySelector('dl')
const head = document.querySelector('thead tr')
const body = document.querySelector('tbody')
const status = document.querySelector('#status')
const money = new Intl.NumberFormat('en-US', { style: 'currency', currency: 'USD' })
const compactMoney = new Intl.NumberFormat('en-US', {
  style: 'currency', currency: 'USD', notation: 'compact', maximumFractionDigits: 1,
})
const fields = new Map()
const balanceChart = document.querySelector('.balance-chart')
const balanceSummary = document.querySelector('#balance-summary')
const chart = balanceChart.querySelector('svg')
let latestBalance

function node(tag, text, parent) {
  const element = document.createElement(tag)
  if (text !== undefined) element.textContent = text
  parent.append(element)
  return element
}

function drawBalance() {
  if (!latestBalance || !chart.clientWidth) return
  const { schedule, months } = latestBalance
  const opening = schedule[0].opening
  const last = schedule.at(-1)
  const left = 58
  const right = chart.clientWidth - 16
  const top = 14
  const bottom = chart.clientHeight - 42
  const x = month => left + (right - left) * month / months
  const y = balance => bottom - (bottom - top) * balance / opening
  const points = [[x(0), y(opening)], ...schedule.map(row => [x(row.month), y(row.closing)])]
  const plot = document.createDocumentFragment()

  function mark(tag, attrs, text) {
    const element = document.createElementNS('http://www.w3.org/2000/svg', tag)
    for (const [name, value] of Object.entries(attrs)) element.setAttribute(name, value)
    if (text !== undefined) element.textContent = text
    plot.append(element)
  }

  for (const amount of [opening, opening / 2, 0]) {
    const level = y(amount)
    mark('line', { class: 'balance-grid', x1: left, x2: right, y1: level, y2: level })
    mark('text', { x: left - 8, y: level + 4, 'text-anchor': 'end' }, compactMoney.format(amount))
  }
  const intervals = chart.clientWidth < 420 ? 2 : 4
  const ticks = new Set(Array.from({ length: intervals + 1 }, (_, i) => Math.round(months * i / intervals)))
  for (const tick of ticks) {
    mark('text', { x: x(tick), y: bottom + 18, 'text-anchor': 'middle' }, tick)
  }
  mark('text', { x: (left + right) / 2, y: bottom + 35, 'text-anchor': 'middle' }, 'Loan term (months)')
  mark('polygon', { class: 'balance-area', points: [...points, [x(last.month), bottom], [left, bottom]].join(' ') })
  mark('polyline', { class: 'balance-line', points: points.join(' ') })
  mark('circle', { class: 'balance-end', cx: x(last.month), cy: y(last.closing), r: 5 })
  chart.replaceChildren(plot)
}

function showBalance(schedule, months) {
  latestBalance = schedule.length ? { schedule, months } : undefined
  balanceChart.hidden = !latestBalance
  if (!latestBalance) return
  const last = schedule.at(-1)
  balanceSummary.textContent = `${money.format(schedule[0].opening)} at month 0 · ${money.format(last.closing)} at month ${last.month}`
  drawBalance()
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
    showBalance(schedule, values.termMonths)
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
new ResizeObserver(drawBalance).observe(chart)
refresh()
