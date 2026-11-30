import { copyFile, mkdir, readdir, rm, writeFile } from 'node:fs/promises'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'

const source = process.argv[2]
const destination = fileURLToPath(new URL('../website/public/book/listing-data/', import.meta.url))
const textFile = /\.(css|html|ixml|js|json|mjs|ndjson|rels|sh|ts|xml|xq|xsl)$/
const files = []

async function collect(directory = '') {
  for (const entry of await readdir(join(source, directory), { withFileTypes: true })) {
    const path = directory ? directory + '/' + entry.name : entry.name
    if (entry.isDirectory()) await collect(path)
    else if (entry.isFile() && textFile.test(entry.name)) files.push(path)
  }
}

await collect()
files.sort()
if (!files.includes('compile.xq') || !files.includes('xl/worksheets/sheet1.xml')) {
  throw new Error('The workbook archive is missing the compiler or worksheet listings')
}
await rm(destination, { force: true, recursive: true })
for (const path of files) {
  const output = join(destination, 'files', path + '.txt')
  await mkdir(dirname(output), { recursive: true })
  await copyFile(join(source, path), output)
}
await writeFile(join(destination, 'index.json'), JSON.stringify(files) + '\n')
