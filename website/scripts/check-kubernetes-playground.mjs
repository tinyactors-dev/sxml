import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { load } from '@tinyactors/sxml'
import { ciQueries } from '../.vitepress/theme/kubernetes-queries.ts'
import { graphFor, plotFor, resultRows } from '../.vitepress/theme/result-data.ts'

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
  const discovery = ciQueries.find(preset => preset.label === 'Discover the data')
  const paths = JSON.parse(evaluate(discovery.query, variables, 'json'))
  const byPath = new Map(paths.map(row => [row.Path, row]))
  assert.equal(byPath.size, paths.length)
  assert.equal(byPath.get('/ci/run').Count, 12)
  assert.equal(byPath.get('/ci/run/case/failure').Count, 2)
  assert.ok(byPath.get('/ci/run/case/@seconds').Count < byPath.get('/ci/run/case').Count)
  assert.match(byPath.get('/ci/tests/test/@name')['Example value'], /^\[It\]/)
  for (const { Path, Count } of paths) {
    assert.equal(Number(evaluate(`count(${Path})`, undefined, 'adaptive')), Count, Path)
  }
  const graphPreset = ciQueries.find(preset => preset.view === 'graph')
  const graph = graphFor(JSON.parse(evaluate(graphPreset.query, variables, 'json')))
  assert.equal(graph.nodes.length, 14)
  assert.equal(graph.edges.length, 24)
  assert.equal(graph.edges.filter(edge => edge.alert && edge.label === 'failed').length, 2)
  assert.ok(graph.nodes.some(node => !node.label.startsWith('[It]') && node.label.includes('ResourceQuota')))
  const chartPreset = ciQueries.find(preset => preset.view === 'chart')
  const chart = plotFor(resultRows(JSON.parse(evaluate(chartPreset.query, variables, 'json'))))
  assert.equal(chart.kind, 'points')
  assert.deepEqual(chart.points.map(point => point.y), metadata.map(run => run.passed))
  console.log('Verified Kubernetes CI queries, source output, reusable data paths, graph and chart.')
} finally {
  context.dispose()
  processor.dispose()
}
