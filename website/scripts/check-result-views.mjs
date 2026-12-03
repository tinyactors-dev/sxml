import assert from 'node:assert/strict'
import { load } from '@tinyactors/sxml'
import { graphFor, plotFor, resultRows, xmlResult } from '../.vitepress/theme/result-data.ts'
import { artworks, artInput, palettes } from '../.vitepress/theme/svg-artworks.ts'

const shapes = resultRows([
  { name: 'Sydney', longitude: 151.2, latitude: -33.9 },
  { name: 'Out of bounds', lon: 245, lat: 15 },
  { name: 'Route', geometry: { type: 'LineString', coordinates: [[11, 12], [13, 14]] } },
  { type: 'Feature', properties: { name: 'Mixed geometry' }, geometry: {
    type: 'GeometryCollection', geometries: [{ type: 'Point', coordinates: [9, 10] }],
  } },
])
assert.deepEqual(shapes.map(entry => entry.shapes[0]?.kind), ['point', undefined, 'line', 'point'])
assert.equal(plotFor(resultRows([{ x: 1, y: '2' }])), undefined)
assert.equal(graphFor({ type: 'Graph', nodes: [{ id: 'a' }, { id: 'a' }], edges: [] }), undefined)
assert.equal(graphFor({ type: 'Graph', nodes: [{ id: 'a' }], edges: [{ source: 'a', target: 'b' }] }), undefined)
assert.equal(xmlResult('<result><svg/></result>').documents[0].name, 'result.xml')

const processor = (await load()).createProcessor()
try {
  const marks = ['use', 'path', 'path', 'g']
  for (const [index, art] of artworks.entries()) {
    for (const [count, phase] of [[art.count, 0], [art.amounts[0], 31]]) {
      const context = processor.parse(artInput(count, phase, palettes[art.palette]))
      let output
      if (art.engine === 'xquery') {
        const query = processor.compileQuery(art.program)
        const value = query.evaluate({ context })
        output = value.serialize({ method: 'xml' })
        value.dispose()
        query.dispose()
      } else {
        const stylesheet = processor.compileStylesheet(art.program)
        output = stylesheet.transform({ source: context }).output
        stylesheet.dispose()
      }
      assert.equal(xmlResult(output).documents[0].name, 'result.svg')
      const image = processor.parse(output)
      const details = processor.evaluate(`array {
        namespace-uri(/*), string(/*/*:title), count(//*:${marks[index]}),
        count(//*:script)
      }`, { context: image })
      assert.deepEqual(JSON.parse(details.serialize({ method: 'json' })), [
        'http://www.w3.org/2000/svg', art.name, count + (index === 3 ? 1 : 0), index === 3 ? 1 : 0,
      ])
      details.dispose()
      image.dispose()
      context.dispose()
    }
  }
} finally {
  processor.dispose()
}
console.log('Verified generic map, chart, and graph inputs and four SVG artworks at multiple settings.')
