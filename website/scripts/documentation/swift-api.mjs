import { readFileSync, readdirSync } from 'node:fs'
import { join, relative } from 'node:path'

const sourceDirectory = 'bindings/swift/Sources/Sxml'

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
  return lines
    .map(line => line.replace(/^\s*\/\/\/\s?/, ''))
    .join('\n')
    .trim()
}

function stripBody(text) {
  let parenDepth = 0
  let bracketDepth = 0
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
    else if (ch === '{' && parenDepth === 0 && bracketDepth === 0) {
      return text.slice(0, i).trim()
    }
  }
  return text.trim()
}

function collectSignature(lines, startIndex) {
  const parts = []
  let idx = startIndex
  let parenDepth = 0
  while (idx < lines.length) {
    const raw = lines[idx]
    parts.push(raw.trim())
    for (const ch of raw) {
      if (ch === '(') parenDepth++
      else if (ch === ')') parenDepth = Math.max(0, parenDepth - 1)
    }
    const joined = parts.join('\n')
    if (parenDepth === 0 && (raw.includes('{') || /\btypealias\b/.test(joined) || /^\s*public\s+(?:static\s+)?(?:let|var)\s+[^={]+$/.test(raw))) {
      break
    }
    if (parenDepth === 0 && raw.includes('=')) {
      break
    }
    idx++
  }
  const full = parts.join('\n')
  return {
    signature: stripBody(full).replace(/\s*=\s*[\s\S]*$/, m => (/\btypealias\b/.test(full) ? m : '')).trim(),
    lastLine: idx + 1,
  }
}

export function readSwift(root) {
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

      const currentOwner = scopeStack.at(-1)?.name
      const prose = cleanDocComment(docLines)
      docLines = []

      const typeMatch = trimmed.match(/^(?:public\s+(?:final\s+|indirect\s+)?)?(class|struct|enum|protocol|extension)\s+([A-Za-z_]\w*)/)
      const isPublic = /^public\b/.test(trimmed)

      if (typeMatch) {
        const [, keyword, name] = typeMatch
        if (keyword === 'extension') {
          const extPublic = isPublic || !trimmed.startsWith('internal ') && !trimmed.startsWith('private ')
          const beforeDepth = depth
          const delta = countBraces(line)
          depth += delta
          if (delta > 0 && extPublic) {
            scopeStack.push({ name, bodyDepth: beforeDepth + 1, isExtension: true })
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
            scopeStack.push({ name, bodyDepth: beforeDepth + 1, isExtension: false })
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
      } else if (isPublic && currentOwner && scopeStack.length === 1 && depth === scopeStack[0].bodyDepth) {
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

      depth += countBraces(line)
      while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
    }
  }

  return symbols
}
