import { existsSync, readFileSync, readdirSync } from 'node:fs'
import { join, relative } from 'node:path'
import { fileURLToPath } from 'node:url'

const sourceDirectory = 'bindings/swift/Sources/Sxml'

export function sanitizeBindingProse(raw) {
  if (!raw) return ''
  return raw
    // Drop internal golden-file provenance lines.
    .replace(/^\s*Golden(?: file)?:\s*[^\n]*(?:\n(?![ \t]*\n)[^\n]*)*/gim, '')
    // Drop internal header/glossary/decision parentheticals like "(include/sxml/processor.h, "Optional features"; D189)" or "(D213)".
    .replace(/\s*\((?:[^()]*?;\s*)?D\d+(?:,\s*D\d+)*\)/g, '')
    .replace(/\s*\(docs\/[A-Z]+\.md[^)]*\)/g, '')
    .replace(/;\s*D\d+(?:,\s*D\d+)*/g, '')
    .replace(/\s*\(include\/sxml\/[a-z_]+\.h\)/g, '')
    // Clean any double spaces left before punctuation (not leading dots like `.fast`).
    .replace(/[ \t]+([.,;:])(?=\s|$)/g, '$1')
    .replace(/\n{3,}/g, '\n\n')
    .trim()
}

function mapSymbolGraphKind(identifier) {
  switch (identifier) {
    case 'swift.class': return 'class'
    case 'swift.struct': return 'struct'
    case 'swift.enum': return 'enum'
    case 'swift.protocol': return 'protocol'
    case 'swift.typealias': return 'type'
    case 'swift.enum.case': return 'case'
    case 'swift.method':
    case 'swift.type.method':
    case 'swift.init':
      return 'method'
    case 'swift.property':
    case 'swift.type.property':
      return 'property'
    default:
      return undefined
  }
}

function formatSwiftSignature(signature) {
  if (signature.length <= 76 || signature.includes('\n')) return signature
  const openIdx = signature.indexOf('(')
  if (openIdx < 0) return signature
  let depth = 0
  let bracketDepth = 0
  let closeIdx = -1
  const splits = []
  for (let i = openIdx; i < signature.length; i++) {
    const ch = signature[i]
    if (ch === '(') depth++
    else if (ch === ')') {
      depth--
      if (depth === 0) { closeIdx = i; break }
    } else if (ch === '[') bracketDepth++
    else if (ch === ']') bracketDepth = Math.max(0, bracketDepth - 1)
    else if (ch === ',' && depth === 1 && bracketDepth === 0) {
      splits.push(i)
    }
  }
  if (closeIdx < 0 || splits.length === 0) return signature
  const head = signature.slice(0, openIdx + 1)
  const tail = signature.slice(closeIdx)
  const params = []
  let start = openIdx + 1
  for (const pos of splits) {
    params.push(signature.slice(start, pos).trim())
    start = pos + 1
  }
  params.push(signature.slice(start, closeIdx).trim())
  return head + '\n  ' + params.join(',\n  ') + '\n' + tail
}

function readSwiftSymbolGraph(root, symbolGraphPath) {
  const graph = JSON.parse(readFileSync(symbolGraphPath, 'utf8'))
  const sourcePrefix = join(root, sourceDirectory) + '/'
  const symbols = []
  const seen = new Map()

  function pushSymbol(entry) {
    const existing = seen.get(entry.name)
    if (existing) {
      if (!existing.signature.includes(entry.signature)) {
        existing.signature = existing.signature + '\n' + entry.signature
      }
      if (!existing.prose && entry.prose) existing.prose = entry.prose
      if (entry.lastLine > existing.lastLine && entry.file === existing.file) {
        existing.lastLine = entry.lastLine
      }
      return
    }
    seen.set(entry.name, entry)
    symbols.push(entry)
  }

  for (const sym of graph.symbols ?? []) {
    const uri = sym.location?.uri
    if (!uri || !uri.startsWith('file://')) continue
    const fullPath = fileURLToPath(uri)
    if (!fullPath.startsWith(sourcePrefix)) continue
    const kind = mapSymbolGraphKind(sym.kind?.identifier)
    if (!kind) continue
    const path = sym.pathComponents ?? []
    if (path.length === 0 || path.length > 2) continue

    const owner = path.length === 2 ? path[0] : undefined
    const rawLeaf = path.at(-1)
    const leaf = rawLeaf.replace(/\(.*$/, '')
    const name = owner ? `${owner}.${leaf}` : leaf
    const rawSig = (sym.declarationFragments ?? []).map(fragment => fragment.spelling).join('').trim()
    const signature = formatSwiftSignature(rawSig)
    const docLines = sym.docComment?.lines?.map(line => line.text) ?? []
    const prose = sanitizeBindingProse(docLines.join('\n'))
    const line = (sym.location?.position?.line ?? 0) + 1

    pushSymbol({
      name,
      owner,
      kind,
      file: relative(root, fullPath),
      line,
      lastLine: line,
      signature,
      prose,
    })
  }

  return symbols
}

function countBraces(line) {
  let delta = 0
  let inString = false
  let escaped = false
  for (let i = 0; i < line.length; i++) {
    const ch = line[i]
    if (!inString && ch === '/' && line[i + 1] === '/') break
    if (inString) {
      if (escaped) escaped = false
      else if (ch === '\\') escaped = true
      else if (ch === '"') inString = false
      continue
    }
    if (ch === '"') inString = true
    else if (ch === '{') delta++
    else if (ch === '}') delta--
  }
  return delta
}

function cleanDocComment(lines) {
  return sanitizeBindingProse(
    lines
      .map(line => line.replace(/^\s*\/\/\/\s?/, ''))
      .join('\n'),
  )
}

function stripBodyAndTopLevelInitializer(text, keepEquals) {
  let parenDepth = 0
  let bracketDepth = 0
  let angleDepth = 0
  let inString = false
  let escaped = false
  for (let i = 0; i < text.length; i++) {
    const ch = text[i]
    if (inString) {
      if (escaped) escaped = false
      else if (ch === '\\') escaped = true
      else if (ch === '"') inString = false
      continue
    }
    if (ch === '"') inString = true
    else if (ch === '(') parenDepth++
    else if (ch === ')') parenDepth = Math.max(0, parenDepth - 1)
    else if (ch === '[') bracketDepth++
    else if (ch === ']') bracketDepth = Math.max(0, bracketDepth - 1)
    else if (ch === '<') angleDepth++
    else if (ch === '>') angleDepth = Math.max(0, angleDepth - 1)
    else if (parenDepth === 0 && bracketDepth === 0 && angleDepth === 0) {
      if (ch === '{') return text.slice(0, i).trim()
      if (!keepEquals && ch === '=' && text[i - 1] !== '=' && text[i + 1] !== '=' && text[i - 1] !== '!' && text[i + 1] !== '>') {
        return text.slice(0, i).trim()
      }
    }
  }
  return text.trim()
}

function collectSignature(lines, startIndex) {
  const parts = []
  let idx = startIndex
  let parenDepth = 0
  let bracketDepth = 0
  let sawOpenParen = false
  while (idx < lines.length) {
    const raw = lines[idx]
    parts.push(raw.trim())
    let inString = false
    let escaped = false
    let hasTopLevelBrace = false
    let hasTopLevelEq = false
    for (let j = 0; j < raw.length; j++) {
      const ch = raw[j]
      if (!inString && ch === '/' && raw[j + 1] === '/') break
      if (inString) {
        if (escaped) escaped = false
        else if (ch === '\\') escaped = true
        else if (ch === '"') inString = false
        continue
      }
      if (ch === '"') inString = true
      else if (ch === '(') { parenDepth++; sawOpenParen = true }
      else if (ch === ')') parenDepth = Math.max(0, parenDepth - 1)
      else if (ch === '[') bracketDepth++
      else if (ch === ']') bracketDepth = Math.max(0, bracketDepth - 1)
      else if (parenDepth === 0 && bracketDepth === 0) {
        if (ch === '{') hasTopLevelBrace = true
        if (ch === '=' && raw[j - 1] !== '=' && raw[j + 1] !== '=') hasTopLevelEq = true
      }
    }
    const joined = parts.join('\n')
    const isTypealias = /\btypealias\b/.test(joined)
    const isSimpleProp = !sawOpenParen && /^\s*public\s+(?:static\s+)?(?:let|var)\s+[^={]+$/.test(raw)
    const isCase = /^\s*case\s+/.test(raw)
    if (parenDepth === 0 && bracketDepth === 0 && (hasTopLevelBrace || isTypealias || isSimpleProp || isCase || hasTopLevelEq)) {
      break
    }
    idx++
  }
  const full = parts.join('\n')
  return {
    signature: stripBodyAndTopLevelInitializer(full, /\btypealias\b/.test(full)),
    lastLine: idx + 1,
  }
}

function readSwiftFromSource(root) {
  const dir = join(root, sourceDirectory)
  const files = readdirSync(dir).filter(name => name.endsWith('.swift')).sort()
  const symbols = []
  const seen = new Map()

  function pushSymbol(entry) {
    const existing = seen.get(entry.name)
    if (existing) {
      if (!existing.signature.includes(entry.signature)) {
        existing.signature = existing.signature + '\n' + entry.signature
      }
      if (!existing.prose && entry.prose) existing.prose = entry.prose
      return
    }
    seen.set(entry.name, entry)
    symbols.push(entry)
  }

  for (const filename of files) {
    const fullPath = join(dir, filename)
    const relPath = relative(root, fullPath)
    const lines = readFileSync(fullPath, 'utf8').split('\n')

    const scopeStack = []
    let depth = 0
    let docLines = []

    for (let i = 0; i < lines.length; i++) {
      const line = lines[i]
      const trimmed = line.trim()

      if (trimmed.startsWith('///')) {
        docLines.push(trimmed)
        continue
      }
      if (trimmed === '' || trimmed.startsWith('//') || trimmed.startsWith('@')) {
        if (trimmed === '' || (trimmed.startsWith('//') && !trimmed.startsWith('///'))) {
          docLines = []
        }
        depth += countBraces(line)
        while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
        continue
      }

      const topScope = scopeStack.at(-1)
      const currentOwner = topScope?.name
      const prose = cleanDocComment(docLines)
      docLines = []

      const typeMatch = trimmed.match(/^(?:public\s+(?:final\s+|indirect\s+)?)?(class|struct|enum|protocol|extension)\s+([A-Za-z_]\w*)/)
      const isPublic = /^public\b/.test(trimmed)

      if (typeMatch) {
        const [, keyword, name] = typeMatch
        if (keyword === 'extension') {
          const extPublic = isPublic || (!trimmed.startsWith('internal ') && !trimmed.startsWith('private '))
          const beforeDepth = depth
          const delta = countBraces(line)
          depth += delta
          if (delta > 0 && extPublic) {
            scopeStack.push({ name, bodyDepth: beforeDepth + 1, kind: 'extension' })
          }
          continue
        }
        if (isPublic && !currentOwner) {
          const { signature, lastLine } = collectSignature(lines, i)
          const kind = keyword === 'class' ? 'class' : keyword === 'struct' ? 'struct' : keyword === 'enum' ? 'enum' : 'protocol'
          pushSymbol({
            name,
            owner: undefined,
            kind,
            file: relPath,
            line: i + 1,
            lastLine,
            signature,
            prose,
          })
          const beforeDepth = depth
          const delta = countBraces(line)
          depth += delta
          if (delta > 0) {
            scopeStack.push({ name, bodyDepth: beforeDepth + 1, kind })
          }
          continue
        }
      }

      if (isPublic && !currentOwner) {
        const aliasMatch = trimmed.match(/^public\s+typealias\s+([A-Za-z_]\w*)/)
        if (aliasMatch) {
          const { signature, lastLine } = collectSignature(lines, i)
          pushSymbol({
            name: aliasMatch[1],
            owner: undefined,
            kind: 'type',
            file: relPath,
            line: i + 1,
            lastLine,
            signature,
            prose,
          })
        }
      } else if (currentOwner && scopeStack.length === 1 && depth === scopeStack[0].bodyDepth) {
        if (topScope.kind === 'enum') {
          const caseMatch = trimmed.match(/^case\s+([A-Za-z_]\w*)/)
          if (caseMatch) {
            const { signature, lastLine } = collectSignature(lines, i)
            pushSymbol({
              name: currentOwner + '.' + caseMatch[1],
              owner: currentOwner,
              kind: 'case',
              file: relPath,
              line: i + 1,
              lastLine,
              signature,
              prose,
            })
            depth += countBraces(line)
            while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
            continue
          }
        }
        if (isPublic) {
          const funcMatch = trimmed.match(/^public\s+(?:static\s+|class\s+)?func\s+([A-Za-z_]\w*)/)
          const initMatch = trimmed.match(/^public\s+(?:convenience\s+)?init[?!]?\s*\(/)
          const propMatch = trimmed.match(/^public\s+(?:static\s+|class\s+)?(?:let|var)\s+([A-Za-z_]\w*)/)
          if (funcMatch) {
            const { signature, lastLine } = collectSignature(lines, i)
            pushSymbol({
              name: currentOwner + '.' + funcMatch[1],
              owner: currentOwner,
              kind: 'method',
              file: relPath,
              line: i + 1,
              lastLine,
              signature,
              prose,
            })
          } else if (initMatch) {
            const { signature, lastLine } = collectSignature(lines, i)
            pushSymbol({
              name: currentOwner + '.init',
              owner: currentOwner,
              kind: 'method',
              file: relPath,
              line: i + 1,
              lastLine,
              signature,
              prose,
            })
          } else if (propMatch) {
            const { signature, lastLine } = collectSignature(lines, i)
            pushSymbol({
              name: currentOwner + '.' + propMatch[1],
              owner: currentOwner,
              kind: 'property',
              file: relPath,
              line: i + 1,
              lastLine,
              signature,
              prose,
            })
          }
        }
      }

      depth += countBraces(line)
      while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
    }
  }

  return symbols
}

export function readSwift(root, symbolGraphPath) {
  if (symbolGraphPath && existsSync(symbolGraphPath)) {
    return readSwiftSymbolGraph(root, symbolGraphPath)
  }
  return readSwiftFromSource(root)
}
