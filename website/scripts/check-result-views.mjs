import assert from 'node:assert/strict'
import { load } from '@tinyactors/sxml'
import { graphFor, plotFor, resultRows, xmlResult } from '../.vitepress/theme/result-data.ts'
import { pointsXml, svgQuery, svgStylesheet } from '../.vitepress/theme/svg-playground.ts'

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
  const query = processor.compileQuery(svgQuery)
  const stylesheet = processor.compileStylesheet(svgStylesheet)
  for (const [source, expected] of [[pointsXml, 1], [pointsXml.replace('failures="1"', 'failures="4"'), 4]]) {
    const context = processor.parse(source)
    const value = query.evaluate({ context })
    const svgOutputs = [value.serialize({ method: 'xml' }), stylesheet.transform({ source: context }).output]
    for (const output of svgOutputs) {
      assert.equal(xmlResult(output).documents[0].name, 'result.svg')
      const image = processor.parse(output)
      const structure = processor.evaluate(`array {
        namespace-uri(/*), count(//*:circle),
        string((/*/*:g/*:text)[1]),
        string((//*:circle)[4]/@cy), string((//*:circle)[4]/@fill)
      }`, { context: image })
      assert.deepEqual(JSON.parse(structure.serialize({ method: 'json' })), [
        'http://www.w3.org/2000/svg', 6, String(expected), '71', '#ffb677',
      ])
      structure.dispose()
      image.dispose()
    }
    value.dispose()
    context.dispose()
  }
} finally {
  processor.dispose()
}
console.log('Verified generic map, chart, and graph inputs and equivalent SVG output from XQuery and XSLT.')
