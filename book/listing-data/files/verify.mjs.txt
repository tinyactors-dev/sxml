import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { resolve } from 'node:path'
import { pathToFileURL } from 'node:url'

const work = resolve(process.argv[2])
const expectedDirectory = resolve(process.argv[3])
const compareNaive = process.argv[4] === '--compare-naive'
const moduleAt = (variant, name) => import(pathToFileURL(resolve(work, variant, name + '.js')))

async function compareEmitters(variant, inputs) {
  const optimized = await moduleAt(variant, 'compiled')
  const naive = await moduleAt(variant, 'naive')
  const cells = optimized.evaluateCells(inputs)
  const baseline = naive.evaluateCells(inputs)
  assert.deepEqual(cells, baseline)
  assert.deepEqual(Object.keys(cells), Object.keys(baseline))
  assert.deepEqual(optimized.calculate(inputs), naive.calculate(inputs))
}

const scenarios = JSON.parse(await readFile(new URL('./scenarios.json', import.meta.url), 'utf8'))
for (const scenario of scenarios) {
  const { evaluateCells, calculate } = await import(pathToFileURL(resolve(work, scenario.variant, 'compiled.js')))
  const expected = JSON.parse(await readFile(resolve(expectedDirectory, `${scenario.name}.json`), 'utf8'))
  const cells = evaluateCells(scenario.inputs)
  for (const [address, actual] of Object.entries(cells)) {
    assert.ok(Number.isFinite(expected[address]), `Missing oracle value at ${scenario.name} Loan!${address}`)
    assert.ok(Math.abs(actual - expected[address]) < 1e-8,
      `${scenario.name}: Loan!${address} produced ${actual}, spreadsheet gave ${expected[address]}`)
  }
  assert.equal(calculate(scenario.inputs).schedule.at(-1).closing, 0)
  if (compareNaive) await compareEmitters(scenario.variant, scenario.inputs)
  console.log(`${scenario.name}: ${Object.keys(cells).length} cells matched`)
}
if (compareNaive) {
  await compareEmitters('irregular', {})
  for (const variant of ['base', 'one-off', 'irregular']) {
    const compact = await readFile(resolve(work, variant, 'compiled.ts'), 'utf8')
    const expanded = await readFile(resolve(work, variant, 'naive.ts'), 'utf8')
    assert.match(compact, /for \(let row = 12;/)
    assert.match(compact, /columnValues\("C", 11, 370\)/)
    assert.match(compact, /function formulaD11\(row: number\)/)
    assert.match(compact, /cells\["D" \+ row\] = formulaD11\(row\)/)
    assert.match(compact, /cells\["D370"\] = formulaD11\(370\)/)
    assert.match(compact, /cells\["D2"\] = formulaD2\(\)/)
    assert.ok(compact.length < expanded.length / 10)
    if (variant === 'irregular') {
      assert.match(compact, /row <= 49/)
      assert.match(compact, /for \(let row = 51;/)
      assert.match(compact, /function formulaD50\(\) \{\s+return sum\(\[cells\["B49"\], cells\["C49"\], cells\["D49"\]\]\)/)
      assert.match(compact, /cells\["D50"\] = formulaD50\(\)/)
      assert.match(compact, /function formulaA50\(\) \{\s+return 40/)
      assert.match(compact, /cells\["A50"\] = formulaA50\(\)/)
    }
  }
  console.log('Compact and straight-line output agree on every cell, its order, and the public results')
}

const { calculate } = await import(pathToFileURL(resolve(work, 'base', 'compiled.js')))
const paymentScenarios = [{ monthlyExtra: 0 }, { monthlyExtra: 200 }, { monthlyExtra: 400 }]
const replies = (await readFile(resolve(work, 'replies.ndjson'), 'utf8')).trim().split('\n').map(JSON.parse)
assert.equal(replies.length, 4)
assert.equal(replies[0].result.protocolVersion, '2025-11-25')
assert.ok(replies[1].result.tools[0].inputSchema.properties.scenarios.items.properties.monthlyExtra)
const result = replies[2].result
assert.deepEqual(result.structuredContent.results, paymentScenarios.map((scenario, index) =>
  ({ scenario: index + 1, ...calculate(scenario).summary })))
assert.deepEqual(JSON.parse(result.content[0].text), result.structuredContent)
assert.equal(replies[3].result.isError, true)
assert.throws(() => calculate({ monthlyExtra: '200' }), /must be a number/)
assert.throws(() => calculate({ other: 2 }), /Unknown input/)
console.log('MCP initialize, discovery, comparison, and invalid input matched')
