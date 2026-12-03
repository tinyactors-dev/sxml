import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { load } from '@tinyactors/sxml'
import { ciQueries } from '../.vitepress/theme/kubernetes-queries.ts'

const raw = await readFile(new URL('../public/playground/kubernetes-ci.xml', import.meta.url), 'utf8')
const metadata = JSON.parse(await readFile(new URL('../playground/kubernetes-ci-runs.json', import.meta.url), 'utf8'))
const summary = await readFile(new URL('../playground/kubernetes-summary.xq', import.meta.url), 'utf8')
const processor = (await load()).createProcessor()
const context = processor.parse(raw)
const variables = { baseline: '2115301199207993344', run: '2115311265822806016' }

function evaluate(program, bindings, method) {
  const query = processor.compileQuery(program)
  try {
    const value = query.evaluate({ context, variables: bindings })
    try {
      return value.serialize({ method })
    } finally {
      value.dispose()
    }
  } finally {
    query.dispose()
  }
}

try {
  assert.deepEqual(JSON.parse(evaluate(summary, undefined, 'json')), metadata)
  assert.equal(metadata.length, 12)
  assert.equal(metadata.filter(run => run.failed).length, 2)
  const [failures, history, timing, skipped] = ciQueries.slice(0, 4)
    .map(preset => JSON.parse(evaluate(preset.query, variables, 'json')))
  assert.equal(failures.length, 1)
  assert.match(failures[0].Test, /ResourceQuota/)
  assert.equal(failures[0].Baseline, 'passed')
  assert.equal(history[0].Failed, 1)
  assert.equal(history[0].Passed, 11)
  assert.equal(timing.length, 25)
  assert.equal(skipped.length, 30)
  assert.ok(skipped.every(row => row.Selected === 'skipped' || row.Selected === 'absent'))
  const xml = evaluate(ciQueries[4].query, variables, 'adaptive')
  assert.match(xml, /<failure>.*context deadline exceeded/)
  const handoff = evaluate(ciQueries[5].query, variables, 'text')
  assert.match(handoff, /^# Kubernetes CI\n/)
  assert.match(handoff, /2115311265822806016\/artifacts\/junit_01.xml/)
  const passing = { ...variables, run: '2115322341104816128' }
  assert.deepEqual(JSON.parse(evaluate(ciQueries[0].query, passing, 'json')), [])
  console.log('Verified Kubernetes report metadata, new failures, recurrence, timing, skips, XML evidence, and Markdown handoff.')
} finally {
  context.dispose()
  processor.dispose()
}
