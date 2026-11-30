import { readdir, readFile } from 'node:fs/promises'
import { load } from '@tinyactors/sxml'

const sxml = await load()
const baseUri = 'https://book.example/'
const reference = new URL('../reference/', import.meta.url)
let failed = false
let checked = 0

for (const language of ['xpath', 'xslt']) {
  const directory = new URL(language + '-reference/', reference)
  for (const name of (await readdir(directory)).filter(name => name.endsWith('.md'))) {
    const page = await readFile(new URL(name, directory), 'utf8')
    const configLine = /^const example = (.+)$/m.exec(page)
    if (!configLine) continue

    const config = JSON.parse(configLine[1])
    const expected = /::: details Expected result\n\n```text\n([\s\S]*?)\n```/.exec(page)[1]
    const processor = sxml.createProcessor()
    try {
      const source = config.inputXml === undefined
        ? undefined : processor.parse(config.inputXml, { uri: baseUri + 'input.xml' })
      const output = language === 'xslt'
        ? processor.compileStylesheet(config.program, { baseUri }).transform({ source }).output
        : processor.evaluate(config.program, { context: source, baseUri }).serialize({
          method: config.method, indent: config.method === 'xml',
        })
      if (output?.replace(/\n+$/, '') !== expected) {
        throw new Error(`expected ${JSON.stringify(expected)}, got ${JSON.stringify(output)}`)
      }
      checked++
    } catch (error) {
      failed = true
      console.error(`${language}/${name}: ${error.message}`)
    } finally {
      processor.dispose()
    }
  }
}

if (failed) process.exitCode = 1
else console.log(`Verified ${checked} XPath and XSLT examples with the site's WebAssembly runtime.`)
