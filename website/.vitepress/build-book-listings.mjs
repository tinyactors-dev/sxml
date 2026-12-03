import { copyFile, mkdir, readFile, readdir, rm, writeFile } from 'node:fs/promises'
import { dirname, extname, join } from 'node:path'
import { fileURLToPath } from 'node:url'
import { createCssVariablesTheme, createHighlighter } from 'shiki'

const source = process.argv[2]
const destination = fileURLToPath(new URL('../public/book/listing-data/', import.meta.url))
const languages = {
  '.c': 'c', '.css': 'css', '.html': 'html', '.ixml': 'ixml', '.js': 'javascript', '.ll': 'asm',
  '.json': 'json', '.mjs': 'javascript', '.ndjson': 'jsonl', '.rels': 'xml',
  '.sh': 'shellscript', '.ts': 'typescript', '.xml': 'xml', '.xq': 'xquery', '.xsd': 'xml', '.xsl': 'xsl',
}
const files = []

async function collect(directory = '') {
  for (const entry of await readdir(join(source, directory), { withFileTypes: true })) {
    const path = directory ? directory + '/' + entry.name : entry.name
    if (entry.isDirectory()) await collect(path)
    else if (entry.isFile() && Object.hasOwn(languages, extname(entry.name))) files.push(path)
  }
}

await collect()
files.sort()
if (!files.includes('compile.xq') || !files.includes('xl/worksheets/sheet1.xml')) {
  throw new Error('The workbook archive is missing the compiler or worksheet listings')
}
await rm(destination, { force: true, recursive: true })
const grammars = await Promise.all(['ixml', 'xquery'].map(async name =>
  JSON.parse(await readFile(new URL(`./theme/grammars/${name}.json`, import.meta.url), 'utf8')),
))
const highlighter = await createHighlighter({
  themes: [createCssVariablesTheme({ name: 'sxml', variablePrefix: '--code-' })],
  langs: [...new Set(Object.values(languages).filter(lang => lang !== 'ixml' && lang !== 'xquery')), ...grammars],
})
try {
  for (const path of files) {
    const input = join(source, path)
    const output = join(destination, 'files', path)
    const code = await readFile(input, 'utf8')
    const palette = []
    const highlights = []
    for (const line of highlighter.codeToTokensBase(code, { lang: languages[extname(path)], theme: 'sxml' })) {
      for (const { offset, content, color } of line) {
        if (!color?.startsWith('var(--code-token-')) continue
        let index = palette.indexOf(color)
        if (index === -1) index = palette.push(color) - 1
        highlights.push([offset, offset + content.length, index])
      }
    }
    await mkdir(dirname(output), { recursive: true })
    await copyFile(input, output + '.txt')
    await writeFile(output + '.json', JSON.stringify({ code, palette, highlights }))
  }
} finally {
  highlighter.dispose()
}
await writeFile(join(destination, 'index.json'), JSON.stringify(files) + '\n')
