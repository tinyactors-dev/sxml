import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { load } from '@tinyactors/sxml'
import { presets } from '../.vitepress/theme/osm-queries.ts'
import { plotFor, resultRows } from '../.vitepress/theme/result-data.ts'

const xml = await readFile(new URL('../public/playground/estonia.xml', import.meta.url), 'utf8')
const sxml = await load()
const processor = sxml.createProcessor()
try {
  const context = processor.parse(xml)
  const expected = new Map([
    ['settlements', { name: 'Tallinn', mapped: true }],
    ['coast', { mapped: true }],
    ['rail', { count: 534, mapped: true }],
    ['lookouts', { mapped: true }],
    ['counts', { count: 5, mapped: false }],
  ])
  for (const preset of presets) {
    const query = processor.compileQuery(preset.query)
    try {
      const result = query.evaluate({ context })
      try {
        const rows = resultRows(JSON.parse(result.serialize({ method: 'json' })))
        const shape = expected.get(preset.id)
        assert.ok(rows.length, preset.id + ' returned no rows')
        assert.equal(rows.every(row => row.shapes.length > 0), shape.mapped, preset.id)
        if (shape.count !== undefined) assert.equal(rows.length, shape.count, preset.id)
        if (shape.name) assert.ok(rows.some(entry => entry.row.name === shape.name), preset.id)
        if (preset.id === 'counts') {
          const plot = plotFor(rows)
          assert.equal(plot.kind, 'bars')
          assert.equal(plot.points.reduce((sum, point) => sum + point.y, 0), 512)
        }
        console.log(preset.id + ': ' + rows.length + ' records')
      } finally {
        result.dispose()
      }
    } finally {
      query.dispose()
    }
  }
} finally {
  processor.dispose()
}
