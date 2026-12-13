import { mkdirSync, readFileSync, readdirSync, writeFileSync } from 'node:fs'
import { basename, dirname, extname, join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { load } from '@tinyactors/sxml'
import { readC } from './c-api.mjs'
import { renderConceptsPage, renderSpecPage } from './concepts.mjs'
import { readJavaScript } from './js-api.mjs'
import { readKotlin } from './kotlin-api.mjs'
import { readSwift, sanitizeBindingProse } from './swift-api.mjs'

const root = fileURLToPath(new URL('../../../', import.meta.url))
const site = join(root, 'website')
const authoring = join(site, 'documentation')
const commit = process.env.SXML_SITE_COMMIT
if (!/^[a-f0-9]{40}$/.test(commit ?? '')) throw new Error('Provide the documentation source commit')
const repository = 'https://github.com/tinyactors-dev/sxml'
const domain = 'https://sxml.tinyactors.dev'
const read = file => readFileSync(file, 'utf8')
function readSxmlVersion() {
  const header = read(join(root, 'include/sxml/version.h'))
  const part = name => {
    const match = header.match(new RegExp(`^#define SXML_VERSION_${name} (\\d+)$`, 'm'))
    if (!match) throw new Error(`Missing SXML_VERSION_${name} in include/sxml/version.h`)
    return match[1]
  }
  return `${part('MAJOR')}.${part('MINOR')}.${part('PATCH')}`
}
const sxmlVersion = readSxmlVersion()
function write(file, content) {
  const output = join(site, file)
  mkdirSync(dirname(output), { recursive: true })
  writeFileSync(output, content)
}
const tick = String.fromCharCode(96)
const fence = tick.repeat(3)
const code = value => tick + value + tick
const block = (language, value) => fence + language + '\n' + value.trimEnd() + '\n' + fence
const markdownLink = (title, href) => '[' + title + '](' + href + ')'
const sort = entries => [...entries].sort((a, b) => a.name.localeCompare(b.name, 'en'))
const words = text => [...new Set(text.match(/\b[A-Za-z_]\w*\b/g) ?? [])]
const unique = values => [...new Set(values)]
const source = entry => repository + '/blob/' + commit + '/' + entry.file +
  '#L' + entry.line + (entry.lastLine > entry.line ? '-L' + entry.lastLine : '')
const slug = name => name.toLowerCase().replace(/[^a-z0-9_]+/g, '-').replace(/^-|-$/g, '')
const cleanText = value => value.replaceAll('&', '&amp;').replaceAll('<', '&lt;').replaceAll('>', '&gt;')
const clean = value => value.split(/(`[^`]+`)/g).map((part, idx) => (idx % 2 === 1 ? part : cleanText(part))).join('')
const body = (...parts) => parts.filter(Boolean).join('\n\n') + '\n'
const heading = (level, title) => '#'.repeat(level) + ' ' + title
const related = (label, entries) => entries.length ? label + ' ' + entries.join(' · ') : ''

const binding = await load()
const processor = binding.createProcessor()
const catalogQuery = processor.compileQuery(read(join(authoring, 'catalog.xq')))
function catalog(file) {
  const document = processor.parse(read(join(authoring, file)))
  const result = catalogQuery.evaluate({ context: document })
  try {
    return JSON.parse(result.serialize({ method: 'json' }))
  } finally {
    result.dispose()
    document.dispose()
  }
}
const { pages } = catalog('guides.xml')
const { modules } = catalog('modules.xml')
const { notes } = catalog('notes.xml')
const { glossary } = catalog('glossary.xml')
const { notes: javascriptNotes } = catalog("javascript-notes.xml")
catalogQuery.dispose()
const hostApiQuery = processor.compileQuery(read(join(authoring, 'host-api.xq')))
const hostApiDoc = processor.parse(read(join(root, 'bindings/host/api.xml')))
const hostApiResult = hostApiQuery.evaluate({ context: hostApiDoc })
const hostApi = JSON.parse(hostApiResult.serialize({ method: 'json' }))
hostApiResult.dispose()
hostApiDoc.dispose()
hostApiQuery.dispose()
processor.dispose()
const pageIds = new Set(pages.map(page => page.id))
if (pageIds.size !== pages.length) throw new Error('Duplicate guide route')
const c = sort(readC(root, resolve(process.argv[2]))).map(entry => ({
  ...entry,
  module: basename(entry.file, '.h'),
  prose: notes[entry.name] || entry.prose,
  source: source(entry),
  url: '/reference/c/' + basename(entry.file, '.h') + '#' + entry.name,
}))
const cByName = new Map(c.map(entry => [entry.name, entry]))
for (const name of Object.keys(notes)) {
  if (!cByName.has(name)) throw new Error('C annotation for missing symbol ' + name)
}
for (const entry of c) {
  if (!modules[entry.module] || !pageIds.has(modules[entry.module].guide)) {
    throw new Error('Missing C module or module guide for ' + entry.name)
  }
  if (['type', 'function'].includes(entry.kind) && !entry.prose) {
    throw new Error('Missing C contract for ' + entry.name)
  }
}

const js = sort(readJavaScript(root, join(site, 'public/api/javascript/types')))
const classes = new Set(js.filter(entry => entry.kind === 'class').map(entry => entry.name))
const jsEnumNames = new Set(hostApi.enums.map(e => e.jsName).filter(Boolean))
const jsCoreExportNames = new Set([
  'load', 'LoadOptions', 'WasmSource', 'Resolver', 'ResourceRequest',
  'ProcessorOptions', 'Input', 'JsonData', 'CodeLanguageOptions',
  'SerializationOptions', 'ExiOptions',
])
for (const entry of js) {
  const family = entry.owner ?? entry.name
  if (classes.has(family)) entry.module = slug(family)
  else if (entry.file.endsWith('/stream.ts')) entry.module = 'streams'
  else if (jsEnumNames.has(family)) entry.module = 'enums'
  else if (/^(?:DisassembleOptions|ProgramDisassembly)/.test(family)) entry.module = 'disassembly'
  else if (jsCoreExportNames.has(family)) entry.module = 'exports'
  else entry.module = 'options'
  entry.url = '/reference/javascript/' + entry.module + '#api-' + slug(entry.name)
  entry.source = source(entry)
}
const jsByName = new Map(js.map(entry => [entry.name, entry]))
for (const name of Object.keys(javascriptNotes)) {
  if (!jsByName.has(name)) throw new Error("JavaScript annotation for missing symbol " + name)
}
for (const entry of js) {
  entry.prose = sanitizeBindingProse(javascriptNotes[entry.name] || entry.prose)
  if (!entry.prose) throw new Error("Missing JavaScript contract for " + entry.name)
}
const cliHelp = join(authoring, 'cli-help')
const commands = readdirSync(cliHelp).map(file => basename(file, '.txt')).filter(name => name !== 'index')
const commandHelp = new Map(commands.map(name => [name, read(join(cliHelp, name + '.txt')).trimEnd()]))
const references = new Map([...c, ...js].map(entry => [entry.name, entry.url]))
for (const entry of c) {
  for (const field of entry.fields) references.set(entry.name + '.' + field.name, entry.url + '-' + field.name)
}
for (const namespace of ['array', 'bin', 'data', 'exi', 'exsl', 'file', 'fn', 'graph', 'lex', 'map', 'math', 'tree-sitter']) {
  for (const file of readdirSync(join(site, 'reference', namespace))) {
    if (file.endsWith('.md') && file !== 'index.md') {
      const name = basename(file, '.md')
      references.set(namespace + ':' + name, '/reference/' + namespace + '/' + name)
    }
  }
}

for (const file of readdirSync(join(site, "reference", "xslt-reference"))) {
  if (file.endsWith(".md") && file !== "index.md") {
    const name = basename(file, ".md")
    references.set("xsl:" + name, "/reference/xslt-reference/" + name)
  }
}
function reference(value) {
  const target = references.get(value)
  if (!target) throw new Error('Unknown reference symbol ' + value)
  return markdownLink(code(value), target)
}
references.set('fn:put', '/guide/updates#fn-put')
const jsReceivers = {
  sxml: 'Sxml', processor: 'Processor', value: 'Value', book: 'Value',
  query: 'XQuery', expression: 'XPathExpression', stylesheet: 'Stylesheet',
  schema: 'Schema', result: 'Value', putDocument: 'PutDocument',
}
function targetFor(label) {
  const command = label.match(/^sxml\s+([a-z]+)(?:\s+--([\w-]+))?/)
  if (command && commandHelp.has(command[1])) {
    if (command[2] && !helpOptions(commandHelp.get(command[1])).some(option => option.name === command[2])) {
      throw new Error('Unrecognized option in command reference ' + label)
    }
    return '/reference/cli/' + command[1] + (command[2] ? '#option-' + command[2] : '')
  }
  const token = label.split(/[\s(#]/)[0]
  if (references.has(token)) return references.get(token)
  const [receiver, member] = token.split('.')
  if (member && jsReceivers[receiver]) return references.get(jsReceivers[receiver] + '.' + member)
  return undefined
}

function crosslink(markdown, { bare = false, strict = false } = {}) {
  let openFence
  return markdown.split('\n').map(line => {
    const marker = line.trimStart().match(/^(?:```+|~~~+)/)?.[0]
    if (marker) {
      openFence = openFence === marker ? undefined : openFence ?? marker
      return line
    }
    if (openFence) return line
    return line.split(/(\[[^\]]*\]\([^)]*\)|`[^`]+`)/g).map((part, index) => {
      if (index % 2 && part.startsWith('[')) return part
      if (index % 2 && part.startsWith(tick)) {
        const label = part.slice(1, -1)
        const target = targetFor(label)
        if (!target && strict &&
            /^(?:sxml_|[A-Z]\w+\.[a-z]+|(?:fn|tree-sitter):)/.test(label) &&
            !/\.(?:swift|xcframework|kt|kts|txt|jar|aar|zip|xml|json|c|h|md|pc)$/.test(label)) {
          throw new Error('Unresolved authoring reference ' + label)
        }
        return target ? markdownLink(part, target) : part
      }
      if (!bare) return part
      return part.replace(/\b(?:sxml_\w+|(?:fn|tree-sitter|array|map|math|bin|file|xsl):[\w-]+|SXML_[A-Z0-9_]+)\b/g,
        value => references.has(value) ? reference(value) : value)
    }).join('')
  }).join('\n')
}

const apiLookup = language => body(
  '<script setup>\nimport ApiLookup from "../../.vitepress/theme/ApiLookup.vue"\n</script>',
  '<ApiLookup language="' + language + '" />',
).trim()
const tocLine = entry => markdownLink(code(entry.name), entry.url)
function signatureLinks(entry, lookup) {
  return words(entry.signature).filter(name => name !== entry.name && lookup.has(name)).slice(0, 7).map(reference)
}
function cEntry(entry) {
  const guide = modules[entry.module].guide
  const forward = words(entry.signature).filter(name => name !== entry.name && cByName.has(name))
  const family = entry.name.replace(/_(?:memory_requirements|create|initialize|finalize|destroy|retain|release|poll|begin|clear|evaluate|parse)$/, '')
  const operations = c.filter(other => other.name !== entry.name && other.kind === 'function' &&
    (entry.kind === 'type' ? words(other.signature).includes(entry.name) : other.name.startsWith(family + '_')))
    .slice(0, 5).map(other => other.name)
  const fields = entry.fields.map(field => body(
    '#### ' + code(field.name) + ' {#' + entry.name + '-' + field.name + '}',
    code(field.type),
    field.prose && crosslink(clean(field.prose), { bare: true }),
    related('Field types', words(field.type).filter(name => name !== entry.name && cByName.has(name)).map(reference)),
  ).trim())
  const constants = entry.constants.map(constant => reference(constant.name))
  return body(
    '### ' + code(entry.name) + ' {#' + entry.name + '}',
    entry.prose && crosslink(clean(entry.prose), { bare: true }),
    block('c', entry.signature),
    markdownLink('View on GitHub', entry.source),
    related('See also', [markdownLink(pages.find(page => page.id === guide).title, '/guide/' + guide),
      ...unique([...forward, ...operations]).slice(0, 9).map(reference)]),
    related('Values', constants),
    ...fields,
  ).trim()
}
const cGroups = new Map(Object.entries(modules).map(([id, module]) => [id, {
  ...module, entries: c.filter(entry => entry.module === id),
}]))
const cSidebar = [{ text: 'Public C API', link: '/reference/c/' }]
for (const [id, group] of cGroups) {
  if (!group.entries.length) continue
  cSidebar.push({ text: group.title, link: '/reference/c/' + id })
  const sections = [['Functions', ['function']], ['Types', ['type']], ['Constants and macros', ['macro', 'constant']]]
  write('reference/c/' + id + '.md', body(
    heading(1, group.title),
    group.body,
    markdownLink('Guide', '/guide/' + group.guide) + ' · ' + markdownLink('All public C headers', '/reference/c/'),
    ...sections.flatMap(([label, kinds]) => {
      const entries = group.entries.filter(entry => kinds.includes(entry.kind))
      if (!entries.length) return []
      return [heading(2, label), entries.map(tocLine).join(' · '), ...entries.map(cEntry)]
    }),
  ))
}
write('reference/c/index.md', body(
  heading(1, 'Public C API'),
  'Find the contract for a function or type by public header. Each entry includes its declaration and links to the source used for this site build.',
  '[Start with the C embedder guide](/guide/c) · [Machine-readable API inventory](/api/c.json)',
  apiLookup('c'),
  '## Public headers',
  ...[...cGroups].filter(([, group]) => group.entries.length).map(([id, group]) =>
    '- ' + markdownLink(group.title, '/reference/c/' + id) + ' · ' + code('sxml/' + id + '.h') + '\n  ' + group.body),
))

const jsGroups = new Map([
  ['exports', 'Entry point and core types'],
  ['options', 'Request and result types'],
  ['enums', 'Shared enumerations'],
  ['streams', 'Streams and adapters'],
  ['disassembly', 'Bytecode disassembly types'],
  ...js.filter(entry => entry.kind === 'class').map(entry => [entry.module, entry.name]),
])
const jsSidebar = [{ text: 'JavaScript API', link: '/reference/javascript/' }]
const jsGuide = entry => entry.module === 'streams' || /(?:Stream|Sink|Source|Chunk|Reader)/.test(entry.name)
  ? '/guide/streaming' : /(?:Resolver|Resource|Host|Error|Limit)/.test(entry.name)
    ? '/guide/hosts' : /(?:Schema|Validation|Schematron)/.test(entry.name) ? '/guide/validation'
      : /(?:EXI|Exi|Serial)/.test(entry.name) ? '/guide/formats' : '/guide/javascript'
function renderCompactMember(member, linkFn) {
  const id = 'api-' + slug(member.name)
  const sig = member.signature.replace(/\s+/g, ' ').trim()
  const desc = member.prose ? ' — ' + linkFn(clean(member.prose)) : ''
  return '- <span id="' + id + '"></span>' + code(sig) + desc + ' (' + markdownLink('source', member.source) + ')'
}
function jsEntry(entry, level) {
  const members = js.filter(other => other.owner === entry.name)
  const uses = js.filter(other => other !== entry && !other.owner && words(other.signature).includes(entry.name))
  const seeAlso = unique([
    ...(entry.owner ? [reference(entry.owner)] : []),
    ...signatureLinks(entry, jsByName),
    ...uses.slice(0, 3).map(other => reference(other.name)),
  ])
  const compactMembers = entry.kind !== 'class' && members.length > 0
  return body(
    heading(level, code(entry.name)) + ' {#api-' + slug(entry.name) + '}',
    entry.prose && crosslink(clean(entry.prose), { bare: true }),
    block('ts', entry.signature),
    markdownLink('View on GitHub', entry.source),
    related('See also', [markdownLink('Usage guide', jsGuide(entry)), ...seeAlso]),
    !compactMembers && members.length && related('Members', members.map(tocLine)),
    ...(compactMembers
      ? [members.map(member => renderCompactMember(member, text => crosslink(text, { bare: true }))).join('\n')]
      : members.map(member => jsEntry(member, level + 1))),
  ).trim()
}
for (const [id, title] of jsGroups) {
  const entries = js.filter(entry => entry.module === id && !entry.owner)
  if (!entries.length) continue
  jsSidebar.push({ text: title, link: '/reference/javascript/' + id })
  write('reference/javascript/' + id + '.md', body(
    heading(1, title),
    '[JavaScript guide](/guide/javascript) · [All exports](/reference/javascript/)',
    entries.length > 1 && entries.map(tocLine).join(' · '),
    ...entries.map(entry => jsEntry(entry, 2)),
  ))
}
const typePath = 'public/api/javascript/types'
const definitions = readdirSync(join(site, typePath)).filter(file => file.endsWith('.d.ts')).sort()
const typeDownloads = definitions.map(name => markdownLink(name, '/api/javascript/types/' + name)).join(' · ')
const loadEntry = jsByName.get('load')
write('reference/javascript/index.md', body(
  heading(1, 'JavaScript and TypeScript API'),
  'The `@tinyactors/sxml` package exports the WebAssembly loader (`load`), processors, compiled programs, values, stream adapters, and types for requests and results.',
  '[Start with the JavaScript guide](/guide/javascript) · [Binding recipes](/guide/javascript-recipes) · [Machine-readable API inventory](/api/javascript.json)',
  '## Entry point',
  'Call ' + markdownLink(code('load()'), loadEntry.url) + ' once to instantiate the WebAssembly module, then create one or more ' + markdownLink(code('Processor'), jsByName.get('Processor').url) + ' handles:',
  block('ts', 'import { load } from \'@tinyactors/sxml\'\n\nconst sxml = await load()\nconst processor = sxml.createProcessor()'),
  apiLookup('javascript'),
  '## API reference',
  ...jsSidebar.slice(1).map(item => '- ' + markdownLink(item.text, item.link)),
  '## TypeScript definitions',
  'TypeScript resolves the package definitions automatically for a normal npm installation. These standalone declarations were generated from the source commit linked throughout this reference. When downloading them, keep the files together.',
  typeDownloads,
))

function crosslinkLocal(markdown, byName) {
  return markdown.split(/(\[[^\]]*\]\([^)]*\)|`[^`]+`)/g).map((part, idx) => {
    if (idx % 2 === 1 && part.startsWith(tick)) {
      const label = part.slice(1, -1)
      const token = label.split(/[\s(#]/)[0]
      const target = byName.get(token)?.url
      return target ? markdownLink(part, target) : part
    }
    return part
  }).join('')
}

function buildBindingReference({ id, label, codeLanguage, guideUrl, intro, entrySnippet, rawSymbols, primaryKinds }) {
  const entries = sort(rawSymbols)
  const primaryTypes = new Set(entries
    .filter(entry => !entry.owner && (primaryKinds.includes(entry.kind) || entry.name === 'Sxml'))
    .map(entry => entry.name))
  const enumTypes = new Set(entries
    .filter(entry => !entry.owner && entry.kind === 'enum' && !primaryTypes.has(entry.name))
    .map(entry => entry.name))
  for (const entry of entries) {
    const family = entry.owner ?? entry.name
    entry.module = primaryTypes.has(family) ? slug(family) : enumTypes.has(family) ? 'enums' : 'types'
    entry.url = '/reference/' + id + '/' + entry.module + '#api-' + slug(entry.name)
    entry.source = source(entry)
  }
  const byName = new Map(entries.map(entry => [entry.name, entry]))
  // A member of a type the reference does not document (a Kotlin extension
  // function on OutputStream) is an entry of its own.
  const isTopLevel = entry => !entry.owner || !byName.has(entry.owner)
  const localRef = name => markdownLink(code(name), byName.get(name).url)
  const groups = new Map([
    ['types', 'Options, results, and errors'],
    ['enums', 'Enumerations'],
    ...entries.filter(entry => !entry.owner && primaryTypes.has(entry.name)).map(entry => [entry.module, entry.name]),
  ])
  const sidebar = [{ text: label, link: '/reference/' + id + '/' }]
  const renderEntry = (entry, level) => {
    const members = entries.filter(other => other.owner === entry.name)
    const relatedTypes = unique([
      ...(entry.owner && byName.has(entry.owner) ? [entry.owner] : []),
      ...words(entry.signature).filter(name => name !== entry.name && byName.has(name)).slice(0, 7),
    ]).map(localRef)
    const compactMembers = !primaryTypes.has(entry.name) && members.length > 0
    return body(
      heading(level, code(entry.name)) + ' {#api-' + slug(entry.name) + '}',
      entry.prose && crosslinkLocal(clean(entry.prose), byName),
      block(codeLanguage, entry.signature),
      markdownLink('View on GitHub', entry.source),
      related('See also', [markdownLink('Usage guide', guideUrl), ...relatedTypes]),
      !compactMembers && members.length && related('Members', members.map(tocLine)),
      ...(compactMembers
        ? [members.map(member => renderCompactMember(member, text => crosslinkLocal(text, byName))).join('\n')]
        : members.map(member => renderEntry(member, level + 1))),
    ).trim()
  }
  for (const [groupId, title] of groups) {
    const topEntries = entries.filter(entry => entry.module === groupId && isTopLevel(entry))
    if (!topEntries.length) continue
    sidebar.push({ text: title, link: '/reference/' + id + '/' + groupId })
    write('reference/' + id + '/' + groupId + '.md', body(
      heading(1, title),
      markdownLink(label.replace(/ API$/, ' guide'), guideUrl) + ' · ' + markdownLink('All ' + label + ' types', '/reference/' + id + '/'),
      topEntries.length > 1 && topEntries.map(tocLine).join(' · '),
      ...topEntries.map(entry => renderEntry(entry, 2)),
    ))
  }
  write('reference/' + id + '/index.md', body(
    heading(1, label),
    intro,
    markdownLink('Start with the ' + label.replace(/ API$/, '') + ' guide', guideUrl) +
      ' · ' + markdownLink('Concepts & Host API', '/guide/concepts') +
      ' · ' + markdownLink('Machine-readable API inventory', '/api/' + id + '.json'),
    entrySnippet && body('## Entry point', block(codeLanguage, entrySnippet)).trim(),
    apiLookup(id),
    '## API reference',
    ...sidebar.slice(1).map(item => '- ' + markdownLink(item.text, item.link)),
  ))
  return { entries, sidebar }
}

const { entries: swift, sidebar: swiftSidebar } = buildBindingReference({
  id: 'swift',
  label: 'Swift API',
  codeLanguage: 'swift',
  guideUrl: '/guide/swift',
  intro: 'The Sxml Swift 6 module calls the sxml C API directly, with ARC memory management, Swift 6 non-Sendable isolation, typed errors, and prebuilt archives for macOS, iOS, and Linux.',
  entrySnippet: 'import Sxml\n\nlet processor = try Processor()\nlet doc = try processor.parse("<jobs><job name=\'build\'/></jobs>")\nlet result = try processor.evaluate("/jobs/job/@name ! string()", context: doc)',
  rawSymbols: readSwift(root, process.argv[3]),
  primaryKinds: ['class'],
})

const { entries: kotlin, sidebar: kotlinSidebar } = buildBindingReference({
  id: 'kotlin',
  label: 'Kotlin API',
  codeLanguage: 'kotlin',
  guideUrl: '/guide/kotlin',
  intro: 'The dev.tinyactors.sxml package calls the sxml C API through JNI, with AutoCloseable handles, content-hashed native loading, and self-contained JVM JAR and Android AAR archives.',
  entrySnippet: 'import dev.tinyactors.sxml.Processor\n\nProcessor().use { processor ->\n    val doc = processor.parse("<jobs><job name=\'build\'/></jobs>")\n    val result = processor.evaluate("/jobs/job/@name ! string()", context = doc)\n}',
  rawSymbols: readKotlin(root),
  primaryKinds: ['class', 'object'],
})

function sections(markdown) {
  const headings = [...markdown.matchAll(/^## (.+)$/gm)]
  return new Map(headings.map((match, index) => [
    match[1], markdown.slice(match.index + match[0].length, headings[index + 1]?.index).trim(),
  ]))
}

const cliReadme = sections(read(join(root, 'apps/sxml/README.md')))
const cliSidebar = [{ text: 'CLI reference', link: '/reference/cli/' }]
const cliInventory = {}
function helpOptions(help) {
  return help.split('\nOptions:\n')[1]?.split(/\n\n/)[0].split('\n').map(line => {
    const fields = line.trim().match(/^(.*?)\s{2,}(\S.*)$/)
    const name = fields?.[1].match(/--([\w-]+)/)?.[1]
    if (!name) throw new Error('Unrecognized CLI option ' + line)
    return { name, syntax: fields[1], description: fields[2] }
  }) ?? []
}
function optionsSection(options) {
  return body('## Options', ...options.map(option => body(
    '### ' + code(option.syntax) + ' {#option-' + option.name + '}',
    crosslink(option.description, { bare: true }),
  ).trim())).trim()
}
for (const command of commands) {
  const help = commandHelp.get(command)
  const [summary, , usage] = help.split('\n')
  const description = summary.split(' - ')[1]
  const helpBody = help.split('\n\n').slice(2).join('\n\n').split('\nOptions:\n')[0]
  const options = helpOptions(help)
  const examples = help.split('\nExamples:\n')[1]
  const chapter = cliReadme.get('sxml ' + command)
    ?.replace(/\]\(#sxml-([a-z]+)\)/g, '](/reference/cli/$1)')
    .replaceAll('](#exi-options)', '](/reference/cli/decode#exi-options)')
    .replaceAll('](../../docs/book/src/source-code.md#supplying-your-own-language)', '](/guide/source-code#query-a-syntax-tree)')
  cliSidebar.push({ text: command, link: '/reference/cli/' + command })
  cliInventory[command] = { description, usage, options, url: '/reference/cli/' + command, help }
  write('reference/cli/' + command + '.md', body(
    heading(1, 'sxml ' + command),
    description + '.',
    block('text', usage),
    crosslink(helpBody, { bare: true }),
    optionsSection(options),
    examples && body('## Quick examples', block('sh', examples)),
    chapter && body('## Usage and examples', crosslink(chapter, { bare: true })),
    body('::: details Help output', block('text', help), ':::'),
  ))
}
const globalHelp = read(join(cliHelp, 'index.txt'))
cliInventory.global = { options: helpOptions(globalHelp), help: globalHelp, url: '/reference/cli/' }
write('reference/cli/index.md', body(
  '# SXML CLI',
  'Work with XML and EXI files, query data, run stylesheets, and validate documents. Results go to stdout and diagnostics to stderr. A file operand of ' + code('-') + ' reads stdin where documented.',
  '## Install',
  crosslink(cliReadme.get('Install') ?? '').replace('README.md says', '[README.md](' + repository + '/blob/' + commit + '/README.md#install) says'),
  '[Download prebuilt CLI releases](' + repository + '/releases/latest)',
  '## First query',
  'Pipe a small XML document from a POSIX shell and select the name of the queued job.',
  block('sh', read(join(authoring, 'examples', 'cli-quickstart.sh'))),
  'The result is the string ' + code('"build"') + '. Save a longer XPath expression in a file and use [the XQuery command](/reference/cli/xquery) to run it without shell quoting.',
  '## Commands',
  ...commands.map(command => '- ' + markdownLink(code('sxml ' + command), '/reference/cli/' + command) +
    ' · ' + cliInventory[command].description),
  optionsSection(cliInventory.global.options),
  '## Exit codes',
  crosslink(cliReadme.get('Exit codes') ?? ''),
  '## Sample inputs',
  crosslink(cliReadme.get('Sample files') ?? ''),
  body('::: details Global help output', block('text', globalHelp), ':::'),
))

const exampleFile = /\{\{example:([A-Za-z0-9.-]+)\}\}/g
const exampleDirectory = join(authoring, 'examples')
for (const name of readdirSync(exampleDirectory)) {
  write('public/api/examples/' + name, read(join(exampleDirectory, name)))
}
const exampleLanguages = {
  '.c': 'c', '.xq': 'xquery', '.mjs': 'js', '.html': 'html',
  '.txt': 'cmake', '.swift': 'swift', '.kt': 'kotlin',
}
const guideSidebar = [
  { text: 'Documentation', link: '/guide/' },
  { text: 'Concepts & Host API', link: '/guide/concepts' },
  { text: 'Core Functions by Object', link: '/guide/host-abi' },
]
const swiftByName = new Map(swift.map(entry => [entry.name, entry.url]))
const kotlinByName = new Map(kotlin.map(entry => [entry.name, entry.url]))
// Each core function's contract is the C reference's: its first paragraph,
// and a link to the whole (the reference leaves out inline functions).
for (const operation of hostApi.operations) {
  const entry = cByName.get(operation.name)
  operation.summary = (entry?.prose ?? '').split(/\n\s*\n/)[0].replace(/\s+/g, ' ').trim()
  operation.url = entry?.url
}
const { markdown: conceptsPage, hostAbiPage, agentMarkdown: conceptsAgentPage } = renderConceptsPage(hostApi, {
  javascript: jsByName,
  kotlin: kotlinByName,
  swift: swiftByName,
})
const specPage = renderSpecPage(read(join(root, 'bindings/host/api.xml')))
write('guide/concepts.md', conceptsPage)
write('guide/host-abi.md', hostAbiPage)
write('guide/host-spec.md', specPage)
write('public/api/guides/concepts.md', conceptsAgentPage)
write('public/api/host.json', read(join(root, 'bindings/host/api.json')))
const glossaryIds = new Set()
const glossaryAliases = new Set()
for (const term of glossary) {
  if (!/^[a-z][a-z0-9-]*$/.test(term.id) || !term.name || !term.definition ||
      !/^\/(?:guide|reference)\//.test(term.guide) || glossaryIds.has(term.id)) {
    throw new Error('Invalid or duplicate glossary entry: ' + term.id)
  }
  glossaryIds.add(term.id)
  for (const alias of term.aliases) {
    if (!alias || glossaryAliases.has(alias)) throw new Error('Invalid or duplicate glossary alias: ' + alias)
    glossaryAliases.add(alias)
  }
}
glossary.sort((left, right) => left.name.localeCompare(right.name, 'en'))
const glossaryPage = body(
  '# Glossary',
  'Plain-language definitions of terms used in the SXML guides.',
  ...glossary.map(term => body(
    '## ' + term.name + ' {#' + term.id + '}',
    term.expansion && '**' + term.expansion + '**',
    clean(term.definition),
    markdownLink('Related guide', term.guide),
  ).trim()),
)
write('guide/glossary.md', glossaryPage)
write('guide/glossary-data.json', JSON.stringify(glossary))
write('public/api/guides/glossary.md', glossaryPage)
write('public/api/glossary.json', JSON.stringify(glossary, null, 2))
const agentTopics = []
for (const page of pages) {
  const path = page.id === 'index' ? '/guide/' : '/guide/' + page.id
  if (page.id !== 'index') guideSidebar.push({ text: page.title, link: path })
  const guide = [heading(1, page.title), page.summary]
  const agent = [...guide]
  const pageExtraRefs = page.id === 'swift' ? swiftByName : page.id === 'kotlin' ? kotlinByName : undefined
  for (const section of page.sections) {
    let sourceBody = section.body.replaceAll('{{version}}', sxmlVersion)
    if (pageExtraRefs) {
      for (const [k, v] of pageExtraRefs) {
        if (!references.has(k)) references.set(k, v)
      }
    }
    let details = crosslink(sourceBody, { strict: true }).replaceAll(
      repository + '/blob/main/', repository + '/blob/' + commit + '/',
    ).replaceAll(repository + '/tree/main/', repository + '/tree/' + commit + '/')
    if (pageExtraRefs) {
      // Rewrite language-specific links so Swift guide links point to /reference/swift/ and Kotlin to /reference/kotlin/.
      for (const [k, v] of pageExtraRefs) {
        const jsUrl = jsByName.get(k)?.url
        if (jsUrl && jsUrl !== v) {
          details = details.replaceAll('[' + code(k) + '](' + jsUrl + ')', '[' + code(k) + '](' + v + ')')
        }
      }
    }
    details = details.replace(exampleFile, (_, file) =>
      block(exampleLanguages[extname(file)], read(join(exampleDirectory, file))))
    if (section.audience === 'agent') {
      guide.push(body('::: details ' + section.title, details, ':::').trim())
    } else {
      if (section.audience) throw new Error('Unknown audience on ' + page.id)
      guide.push(body(heading(2, section.title), details).trim())
    }
    agent.push(body(heading(2, section.title), details).trim())
  }
  write('guide/' + page.id + '.md', body(...guide))
  write('public/api/guides/' + page.id + '.md', body(...agent))
  agentTopics.push('- ' + markdownLink(page.title, domain + '/api/guides/' + page.id + '.md') + ' · ' + page.summary)
}
const recipes = sections(read(join(root, 'bindings/javascript/README.md')))
const recipeNames = ['Optional features', 'Output', 'Streaming', 'XQuery', 'XSLT', 'XSD validation',
  'Schematron validation', 'EXI', 'Code languages', 'Resources', 'Application bundles', 'Errors', 'The step limit', 'Source locations', 'Memory']
const recipeParts = ['# JavaScript binding recipes', '[JavaScript guide](/guide/javascript) · [JavaScript API](/reference/javascript/)']
for (const title of recipeNames) {
  if (!recipes.has(title)) throw new Error('Missing binding README section ' + title)
  recipeParts.push(heading(2, title), crosslink(recipes.get(title), { bare: true }))
}
write('guide/javascript-recipes.md', body(...recipeParts))
guideSidebar.push({ text: 'JavaScript binding recipes', link: '/guide/javascript-recipes' })
guideSidebar.push({ text: 'Glossary', link: '/guide/glossary' })
agentTopics.unshift('- [Concepts & Host API](' + domain + '/api/guides/concepts.md) · ' + hostApi.objects.length + ' handles, threading and lifetime contracts, host operations, and ' + hostApi.enums.length + ' shared enumerations.')
agentTopics.unshift('- [Glossary](' + domain + '/api/guides/glossary.md) · Plain-language definitions of terms used in the guides.')

write('guide/sidebar.json', JSON.stringify({
  guide: guideSidebar,
  c: cSidebar,
  javascript: jsSidebar,
  swift: swiftSidebar,
  kotlin: kotlinSidebar,
  cli: cliSidebar,
}, null, 2))
write('public/api/c.json', JSON.stringify({ commit, modules, symbols: c }, null, 2))
write('public/api/javascript.json', JSON.stringify({ commit, symbols: js }, null, 2))
write('public/api/swift.json', JSON.stringify({ commit, symbols: swift }, null, 2))
write('public/api/kotlin.json', JSON.stringify({ commit, symbols: kotlin }, null, 2))
for (const [language, entries] of [['c', c], ['javascript', js], ['swift', swift], ['kotlin', kotlin]]) {
  write('public/api/lookup-' + language + '.json',
    JSON.stringify(entries.map(({ name, kind, url }) => ({ name, kind, url }))))
}
write('public/api/cli.json', JSON.stringify({ commit, commands: cliInventory }, null, 2))
write('public/llms.txt', body('# SXML',
  '> Portable XML, XPath, XQuery, XSLT, XSD and EXI toolchain for native and WebAssembly hosts.',
  '## Guides',
  agentTopics.join('\n'),
  '## References',
  '- [Public C API inventory](' + domain + '/api/c.json)\n' +
    '- [JavaScript API inventory](' + domain + '/api/javascript.json)\n' +
    '- [Swift API inventory](' + domain + '/api/swift.json)\n' +
    '- [Kotlin API inventory](' + domain + '/api/kotlin.json)\n' +
    '- [Complete CLI help](' + domain + '/api/cli.json)\n' +
    '- [Language and function references](' + domain + '/reference/)\n' +
    '- [Architecture map](' + domain + '/reference/architecture/)\n' +
    '- [Compiler book](' + domain + '/book/)',
  '## Downloads and version',
  [
    '- [Published documentation commit](' + domain + '/build.json)',
    '- [Latest GitHub Release (CLI, C libraries, amalgamation, Swift, Kotlin)](' + repository + '/releases/latest)',
    ...definitions.map(name => '- ' + markdownLink('TypeScript ' + name, domain + '/api/javascript/types/' + name)),
  ].join('\n')))
console.log('Public C API:', c.filter(entry => entry.kind === 'function').length, 'functions,',
  c.filter(entry => entry.kind === 'type').length, 'types')
console.log('JavaScript API:', js.length, 'top-level and member declarations')
console.log('Swift API:', swift.length, 'top-level and member declarations')
console.log('Kotlin API:', kotlin.length, 'top-level and member declarations')
console.log('CLI:', commands.length, 'subcommands,',
  Object.values(cliInventory).reduce((count, item) => count + item.options.length, 0), 'option entries')
