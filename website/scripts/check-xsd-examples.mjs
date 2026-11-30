import { readdir, readFile } from 'node:fs/promises'
import { load } from '@tinyactors/sxml'

const directory = new URL('../reference/xsd-reference/', import.meta.url)
const baseUri = 'https://book.example/'
const sxml = await load()
const pages = (await readdir(directory)).filter(name => name.endsWith('.md') && name !== 'index.md')
let failCount = 0

for (const name of pages) {
  const page = await readFile(new URL(name, directory), 'utf8')
  const example = JSON.parse(/^const example = (.+)$/m.exec(page)[1])
  const alternate = JSON.parse(/^const otherXml = (.+)$/m.exec(page)[1])
  const alternateValidity = page.includes(' alternate-is-valid ') ? 'valid' : 'invalid'
  const resources = new Map(
    Object.entries(example.inlineResources ?? {}).map(([path, text]) => [baseUri + path, text])
  )
  const processor = sxml.createProcessor({ resolver: ({ absoluteUri }) => resources.get(absoluteUri) })
  try {
    const schema = processor.compileSchema({ text: example.program, uri: baseUri + 'schema.xsd' }, { baseUri })
    try {
      for (const [input, expected] of [[example.inputXml, 'valid'], [alternate, alternateValidity]]) {
        const result = schema.validate(input, { uri: baseUri + 'input.xml' })
        result.document?.dispose()
        if (result.validity !== expected) {
          failCount++
          const reports = result.reports.map(report => report.description).join('\n')
          console.error(`${name} expected ${expected}, got ${result.validity}\n${input}\n${reports}`)
        }
      }
    } finally {
      schema.dispose()
    }
  } catch (error) {
    failCount++
    console.error(name, error.message, error.reports ?? '')
  } finally {
    processor.dispose()
  }
}

if (failCount) process.exitCode = 1
else console.log(`Both XML presets passed their expected checks for ${pages.length} XSD examples.`)
