import { readFileSync, readdirSync } from 'node:fs'
import { join, relative, resolve } from 'node:path'

const prefix = 'include/sxml/'

function location(point) {
  return point?.expansionLoc ?? point
}

function commentOf(node) {
  const comment = node.inner?.find(child => child.kind === 'FullComment')
  if (!comment) return ''
  const text = part => part.text ?? part.name ?? part.inner?.map(text).join('') ?? ''
  return (comment.inner ?? []).map(part => (part.inner ?? []).map(text).join(' ').replace(/\s+/g, ' ').trim())
    .filter(Boolean).join('\n\n')
}

function lineAt(source, offset) {
  return source.subarray(0, offset).toString().split('\n').length
}

export function readC(root, astFile) {
  const headers = readdirSync(join(root, prefix)).filter(name => name.endsWith('.h')).sort()
  const buffers = new Map(headers.map(name => [prefix + name, readFileSync(join(root, prefix, name))]))
  const ast = JSON.parse(readFileSync(astFile, 'utf8'))
  const relevant = new Set(['FunctionDecl', 'TypedefDecl', 'RecordDecl', 'EnumDecl', 'VarDecl'])
  const symbols = new Map()
  const claimed = new Set()
  let previousFile
  function save(entry) {
    const prior = symbols.get(entry.name)
    if (!prior || entry.kind === 'type' && entry.signature.includes('{')) symbols.set(entry.name, entry)
  }
  for (const node of ast.inner) {
    const point = location(node.loc)
    if (point?.file) previousFile = relative(root, resolve(root, point.file))
    const file = previousFile
    const source = buffers.get(file)
    if (!source || !relevant.has(node.kind) || (!node.name?.startsWith('sxml_') && node.kind !== 'EnumDecl')) continue
    const begin = location(node.range?.begin)
    const end = location(node.range?.end)
    if (!begin || !end || begin.offset === undefined || end.offset === undefined) continue
    const signature = source.subarray(begin.offset, end.offset + end.tokLen).toString()
    if (node.name && !signature.includes(node.name)) throw new Error('C source range does not match ' + node.name + ' in ' + file)
    const line = lineAt(source, begin.offset)
    const lastLine = lineAt(source, end.offset)
    const fields = (node.inner ?? []).filter(child => child.kind === 'FieldDecl')
      .map(child => ({ name: child.name, type: child.type.qualType, prose: commentOf(child) }))
    const constants = (node.inner ?? []).filter(child => child.kind === 'EnumConstantDecl')
      .filter(child => child.name.startsWith('SXML_')).map(child => ({
        name: child.name, prose: commentOf(child), line: lineAt(source, location(child.loc).offset),
      }))
    const prose = commentOf(node)
    const base = { file, line, lastLine, signature: signature + ';', prose, fields, constants }
    if (node.kind === 'FunctionDecl') {
      if (!/\bSXML_EXPORT\b/.test(signature)) continue
      save({ ...base, kind: 'function', name: node.name })
      claimed.add(file + ':' + line)
      continue
    }
    if (node.name?.startsWith('sxml_')) {
      const prior = symbols.get(node.name)
      if (node.kind === 'TypedefDecl' && prior && prior.signature.includes('{') && signature.includes('{')) {
        save({ ...base, kind: 'type', name: node.name, fields: prior.fields, constants: prior.constants, prose: prose || prior.prose })
      } else {
        save({ ...base, kind: node.kind === 'VarDecl' ? 'constant' : 'type', name: node.name })
      }
    }
    for (const constant of constants) {
      save({ ...constant, file, kind: 'constant', signature: constant.name,
        owner: node.name, lastLine: constant.line, fields: [], constants: [] })
    }
  }
  for (const [file, source] of buffers) {
    const text = source.toString()
    for (const match of text.matchAll(/^#\s*define\s+(SXML_[A-Z0-9_]+)((?:[^\n]*\\\n)*[^\n]*)/gm)) {
      const line = text.slice(0, match.index).split('\n').length
      save({ kind: 'macro', name: match[1], file, line,
        lastLine: line + match[0].split('\n').length - 1, signature: match[0], fields: [], constants: [] })
    }
    // A separate inventory catches unnoticed changes in declaration shape.
    const expected = [...text.matchAll(/^\s*(?:SXML_NODISCARD\s+)?SXML_EXPORT\s+[\s\S]*?\b(sxml_\w+)\s*\(/gm)]
      .map(match => match[1])
    for (const name of expected) {
      if (symbols.get(name)?.kind !== 'function') throw new Error('Missing C public function ' + name)
    }
  }
  if (claimed.size === 0) throw new Error('Clang found no SXML functions')
  return [...symbols.values()]
}
