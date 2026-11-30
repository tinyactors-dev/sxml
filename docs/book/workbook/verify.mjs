import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { resolve } from 'node:path'
import { pathToFileURL } from 'node:url'

const work = resolve(process.argv[2])
const expectedDirectory = resolve(process.argv[3])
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
  console.log(`${scenario.name}: ${Object.keys(cells).length} cells matched`)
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
