import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { load } from '@tinyactors/sxml'
import { runMigration } from '../.vitepress/theme/migration-engine.ts'
import { migrationFixtures } from '../.vitepress/theme/migration-fixtures.ts'

const rule = await readFile(new URL('../.vitepress/theme/migration-plan.xq', import.meta.url), 'utf8')
const processor = (await load()).createProcessor()
try {
  const files = runMigration(processor, rule, migrationFixtures)
  for (const [index, fixture] of migrationFixtures.entries()) {
    assert.equal(files[index].edits, fixture.replacements)
    for (const line of fixture.expected) assert.ok(files[index].updated.includes(line), line)
  }
  assert.match(files[1].plan, /action="skip"/)
  assert.match(files[1].tree, /\n\s*<property_identifier field="property" line="4" column="11"/)
  assert.match(files[1].diff, /^\+  metrics\.record/m)
  assert.equal(files[2].updated, migrationFixtures[2].source)

  const [unicode] = runMigration(processor, rule, [{
    name: 'unicode.ts',
    source: 'import * as metrics from "@example/telemetry"; const note = "🍎"; metrics.track("x")',
  }])
  assert.match(unicode.updated, /metrics\.record\("x"\)/)

  const unmatched = [
    'import * as metrics from "@example/other"; metrics.track("x")',
    'import type * as metrics from "@example/telemetry"; metrics.track("x")',
    'import * as metrics from "@example/telemetry"; metrics?.track("x")',
    'import * as metrics from "@example/telemetry"; function f(metrics: any) { metrics.track("x") }',
  ]
  for (const [index, source] of unmatched.entries()) {
    const [file] = runMigration(processor, rule, [{ name: 'unmatched-' + index + '.ts', source }])
    assert.equal(file.updated, source)
  }
  const partial = runMigration(processor, rule, [
    migrationFixtures[0],
    { name: 'duplicate.ts', source: 'import * as metrics from "@example/telemetry"; const metrics = {}; metrics.track("x")' },
    { name: 'broken.ts', source: 'const x = (' },
  ])
  assert.equal(partial[0].edits, 1)
  assert.match(partial[1].error, /conflicts|duplicate|redeclare/i)
  assert.match(partial[2].error, /expected/i)
  const span = files[1].diffHighlights[4]
  assert.match(files[1].diff.slice(span.start, span.end), /^\+  metrics\.record/)
} finally {
  processor.dispose()
}
console.log('Verified migration fixtures, binding evidence, syntax tree, diff, and rejected edits.')
