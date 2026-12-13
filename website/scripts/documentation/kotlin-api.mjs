import { readFileSync, readdirSync } from 'node:fs'
import { join, relative } from 'node:path'
import { sanitizeBindingProse } from './swift-api.mjs'

const sourceDirectory = 'bindings/kotlin/src/main/kotlin/dev/tinyactors/sxml'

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

function formatKdoc(raw) {
  const unwrapped = raw
    .trim()
    .replace(/^\/\*\*\s*/, '')
    .replace(/\s*\*\/$/, '')
    .split('\n')
    .map(line => line.replace(/^\s*\*\s?/, ''))
    .join('\n')
    .trim()

  const sanitized = sanitizeBindingProse(unwrapped)
  if (!sanitized) return ''

  // Convert KDoc [Symbol] links (not followed by `(`) into backticked code so
  // build.mjs crosslinks them to the matching Kotlin reference entry.
  const withCodeLinks = sanitized
    .split(/(`[^`]+`|\[[^\]]+\]\([^)]+\))/g)
    .map((part, idx) => {
      if (idx % 2 === 1) return part
      return part.replace(/\[([A-Za-z_][\w.]*)\](?!\()/g, '`$1`')
    })
    .join('')

  // Format @param / @return / @throws lines into clean Markdown prose.
  const lines = withCodeLinks.split('\n')
  const out = []
  const params = []
  let currentTag = null

  for (const line of lines) {
    const paramMatch = line.match(/^@param\s+([A-Za-z_]\w*)\s*(.*)$/)
    const returnMatch = line.match(/^@return\s+(.*)$/)
    const throwsMatch = line.match(/^@throws\s+([A-Za-z_][\w.]*)\s*(.*)$/)
    const seeMatch = line.match(/^@see\s+(.*)$/)
    if (paramMatch) {
      currentTag = { kind: 'param', text: `- \`${paramMatch[1]}\`: ${paramMatch[2].trim()}` }
      params.push(currentTag)
    } else if (returnMatch) {
      currentTag = { kind: 'return', text: `**Returns:** ${returnMatch[1].trim()}` }
      params.push(currentTag)
    } else if (throwsMatch) {
      currentTag = { kind: 'throws', text: `**Throws** \`${throwsMatch[1]}\`: ${throwsMatch[2].trim()}` }
      params.push(currentTag)
    } else if (seeMatch) {
      currentTag = null
    } else if (currentTag && line.trim() !== '') {
      currentTag.text += ' ' + line.trim()
    } else {
      currentTag = null
      out.push(line)
    }
  }

  const bodyText = out.join('\n').trim()
  const paramLines = params.filter(p => p.kind === 'param').map(p => p.text)
  const otherTags = params.filter(p => p.kind !== 'param').map(p => p.text)
  const sections = [bodyText]
  if (paramLines.length) sections.push('**Parameters**\n\n' + paramLines.join('\n'))
  if (otherTags.length) sections.push(otherTags.join('\n\n'))
  return sections.filter(Boolean).join('\n\n').trim()
}

function stripBody(text) {
  let parenDepth = 0
  let angleDepth = 0
  let inString = false
  let escaped = false
  let inComment = false
  for (let i = 0; i < text.length; i++) {
    const ch = text[i]
    if (inComment) {
      if (ch === '*' && text[i + 1] === '/') { inComment = false; i++ }
      continue
    }
    if (!inString && ch === '/' && text[i + 1] === '*') { inComment = true; i++; continue }
    if (inString) {
      if (escaped) escaped = false
      else if (ch === '\\') escaped = true
      else if (ch === '"') inString = false
      continue
    }
    if (ch === '"') inString = true
    else if (ch === '(') parenDepth++
    else if (ch === ')') parenDepth = Math.max(0, parenDepth - 1)
    else if (ch === '<') angleDepth++
    else if (ch === '>') angleDepth = Math.max(0, angleDepth - 1)
    else if (parenDepth === 0 && angleDepth === 0 && ch === '{') {
      return text.slice(0, i).trim()
    } else if (parenDepth === 0 && angleDepth === 0 && ch === '=' && !/\btypealias\b/.test(text.slice(0, i))) {
      return text.slice(0, i).trim()
    }
  }
  return text.trim()
}

function collectDeclaration(lines, startIndex) {
  const parts = []
  let idx = startIndex
  let parenDepth = 0
  let inBlockComment = false
  while (idx < lines.length) {
    const raw = lines[idx]
    parts.push(raw.trim())
    let inStr = false
    for (let j = 0; j < raw.length; j++) {
      const ch = raw[j]
      if (inBlockComment) {
        if (ch === '*' && raw[j + 1] === '/') { inBlockComment = false; j++ }
        continue
      }
      if (!inStr && ch === '/' && raw[j + 1] === '*') { inBlockComment = true; j++; continue }
      if (!inStr && ch === '/' && raw[j + 1] === '/') break
      if (ch === '"' && raw[j - 1] !== '\\') inStr = !inStr
      if (inStr) continue
      if (ch === '(') parenDepth++
      else if (ch === ')') parenDepth = Math.max(0, parenDepth - 1)
    }
    if (parenDepth === 0 && !inBlockComment) {
      const trimmed = raw.trim()
      if (trimmed.includes('{') || trimmed.includes('=') || (!trimmed.endsWith(',') && trimmed !== '' && !trimmed.endsWith(':'))) {
        break
      }
    }
    idx++
  }
  return {
    rawLines: lines.slice(startIndex, idx + 1),
    signature: stripBody(parts.join('\n')),
    lastLine: idx + 1,
  }
}

/** The parameters of one line, split at the commas outside brackets. */
function splitTopLevel(line) {
  const parts = []
  let depth = 0
  let start = 0
  for (let i = 0; i < line.length; i++) {
    const ch = line[i]
    if ('<([{'.includes(ch)) depth++
    else if ('>)]}'.includes(ch) && line[i - 1] !== '-') depth--
    else if (ch === ',' && depth === 0) {
      parts.push(line.slice(start, i).trim())
      start = i + 1
    }
  }
  parts.push(line.slice(start).trim())
  return parts.filter(Boolean)
}

/**
 * Extract public primary-constructor `val`/`var` properties (with any KDoc)
 * and return a clean class signature without `internal constructor(...)` noise.
 */
function parseClassHeader(className, headerLines, startLine, relPath) {
  const full = stripBody(headerLines.join('\n'))
  const isInternalCtor = /\binternal\s+constructor\s*\(/.test(full)
  const isPrivateCtor = /\bprivate\s+constructor\s*\(/.test(full)
  const isEnum = /\benum\s+class\b/.test(full)

  // Find primary constructor parameter block `(...)`
  const openIdx = full.indexOf('(')
  let closeIdx = -1
  if (openIdx >= 0) {
    let depth = 0
    let inStr = false
    let inComment = false
    for (let i = openIdx; i < full.length; i++) {
      const ch = full[i]
      if (inComment) {
        if (ch === '*' && full[i + 1] === '/') { inComment = false; i++ }
        continue
      }
      if (!inStr && ch === '/' && full[i + 1] === '*') { inComment = true; i++; continue }
      if (ch === '"' && full[i - 1] !== '\\') inStr = !inStr
      if (inStr) continue
      if (ch === '(') depth++
      else if (ch === ')') {
        depth--
        if (depth === 0) { closeIdx = i; break }
      }
    }
  }

  const properties = []
  if (openIdx >= 0 && closeIdx > openIdx && !isEnum) {
    const inside = full.slice(openIdx + 1, closeIdx)
    // Split top-level comma-separated parameters while tracking line offsets & KDocs.
    let pendingDoc = ''
    let inKdoc = false
    let kdocBuf = []
    const paramLines = inside.split('\n')
    const baseOffset = full.slice(0, openIdx + 1).split('\n').length - 1
    for (let p = 0; p < paramLines.length; p++) {
      const rawLine = paramLines[p]
      const t = rawLine.trim()
      if (inKdoc) {
        kdocBuf.push(rawLine)
        if (t.includes('*/')) {
          inKdoc = false
          pendingDoc = formatKdoc(kdocBuf.join('\n'))
          kdocBuf = []
        }
        continue
      }
      if (t.startsWith('/**')) {
        if (t.includes('*/')) {
          pendingDoc = formatKdoc(t)
        } else {
          inKdoc = true
          kdocBuf = [rawLine]
        }
        continue
      }
      if (t === '' || t.startsWith('//') || t.startsWith('@')) continue
      // Only extract public `val` / `var` properties (skip `internal`/`private` and bare constructor params).
      // A line may hold several parameters (`(val processor: Processor, handle: Long)`).
      for (const parameter of splitTopLevel(t)) {
        if (/^(?:internal|private|protected)\b/.test(parameter)) continue
        const m = parameter.match(/^(?:(?:public|override)\s+)*(val|var)\s+([A-Za-z_]\w*)\s*:\s*([^=]+?)(?:\s*=\s*(.+?))?$/)
        if (m) {
          const [, mut, propName, propType, defaultVal] = m
          const sig = `${mut} ${propName}: ${propType.trim()}${defaultVal ? ' = ' + defaultVal.trim() : ''}`
          properties.push({
            name: `${className}.${propName}`,
            owner: className,
            kind: 'property',
            file: relPath,
            line: startLine + baseOffset + p,
            lastLine: startLine + baseOffset + p,
            signature: sig,
            prose: pendingDoc,
          })
        }
      }
      pendingDoc = ''
    }
  }

  // Produce a clean public signature.
  let cleanSig
  if (isInternalCtor || isPrivateCtor || isEnum) {
    // Strip the internal/private constructor parameter block and any super-constructor call arguments.
    const prefix = full.slice(0, openIdx >= 0 ? openIdx : full.length)
      .replace(/\s*\b(?:internal|private)\s+constructor\b\s*$/, '')
      .trim()
    let suffix = closeIdx >= 0 ? full.slice(closeIdx + 1).trim() : ''
    // Simplify `: SxmlException(\n  ...\n)` to `: SxmlException`
    if (suffix.startsWith(':')) {
      const superTypes = suffix
        .slice(1)
        .replace(/\([\s\S]*?\)/g, '')
        .split(',')
        .map(s => s.trim())
        .filter(Boolean)
      suffix = superTypes.length ? ' : ' + superTypes.join(', ') : ''
    }
    cleanSig = (prefix + suffix).trim()
  } else {
    // Keep public primary constructor (e.g. data classes and Processor), stripping inline KDocs.
    cleanSig = full
      .replace(/\/\*\*[\s\S]*?\*\//g, '')
      .split('\n')
      .map(l => l.trim())
      .filter(Boolean)
      .join('\n')
  }

  return { cleanSig, properties }
}

export function readKotlin(root) {
  const dir = join(root, sourceDirectory)
  const files = readdirSync(dir).filter(name => name.endsWith('.kt')).sort()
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
    let inKdoc = false
    let kdocLines = []
    let pendingDoc = ''

    for (let i = 0; i < lines.length; i++) {
      const line = lines[i]
      const trimmed = line.trim()

      if (inKdoc) {
        kdocLines.push(line)
        if (trimmed.includes('*/')) {
          inKdoc = false
          pendingDoc = formatKdoc(kdocLines.join('\n'))
          kdocLines = []
        }
        continue
      }
      if (trimmed.startsWith('/**')) {
        if (trimmed.includes('*/')) {
          pendingDoc = formatKdoc(trimmed)
        } else {
          inKdoc = true
          kdocLines = [line]
        }
        continue
      }
      if (trimmed === '' || trimmed.startsWith('//') || trimmed.startsWith('@') || trimmed.startsWith('package ') || trimmed.startsWith('import ')) {
        if (trimmed === '') pendingDoc = ''
        depth += countBraces(line)
        while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
        continue
      }

      const prose = pendingDoc
      pendingDoc = ''

      const isNonPublic = /^(?:internal|private|protected)\b/.test(trimmed)

      if (!isNonPublic && depth === 0) {
        const extFunMatch = trimmed.match(/^(?:public\s+)?fun\s+([A-Za-z_]\w*)\.([A-Za-z_]\w*)\s*\(/)
        if (extFunMatch) {
          const [, receiver, methodName] = extFunMatch
          const { signature, lastLine } = collectDeclaration(lines, i)
          pushSymbol({
            name: receiver + '.' + methodName,
            owner: receiver,
            kind: 'method',
            file: relPath,
            line: i + 1,
            lastLine,
            signature,
            prose,
          })
          for (let k = i; k < lastLine; k++) depth += countBraces(lines[k])
          i = lastLine - 1
          continue
        }
        const typeMatch = trimmed.match(/^(?:(?:public|open|sealed|data|enum|value|abstract|final|fun)\s+)*(class|interface|object|typealias)\s+([A-Za-z_]\w*)/)
        if (typeMatch) {
          const [, keyword, name] = typeMatch
          const { rawLines, signature, lastLine } = collectDeclaration(lines, i)
          const kind = keyword === 'typealias' ? 'type'
            : /\benum\s+class\b/.test(trimmed) ? 'enum'
              : /\bdata\s+class\b/.test(trimmed) ? 'data-class'
                : /\bsealed\s+class\b/.test(trimmed) ? 'sealed-class'
                  : keyword === 'object' ? 'object'
                    : keyword === 'interface' ? 'interface' : 'class'
          const { cleanSig, properties } = keyword === 'class'
            ? parseClassHeader(name, rawLines, i + 1, relPath)
            : { cleanSig: signature, properties: [] }
          pushSymbol({
            name,
            owner: undefined,
            kind,
            file: relPath,
            line: i + 1,
            lastLine,
            signature: cleanSig,
            prose,
          })
          for (const prop of properties) pushSymbol(prop)
          for (let k = i; k < lastLine; k++) {
            const before = depth
            const delta = countBraces(lines[k])
            depth += delta
            if (delta > 0 && scopeStack.length === 0) {
              scopeStack.push({ name, bodyDepth: before + 1, kind, isCompanion: false, pastEnumSemicolon: false })
            }
          }
          i = lastLine - 1
          while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
          continue
        }
      }

      const topScope = scopeStack.at(-1)
      if (!isNonPublic && topScope && depth === topScope.bodyDepth) {
        // Enum entries appear before `;` in an enum class body.
        if (topScope.kind === 'enum' && !topScope.isCompanion && !topScope.pastEnumSemicolon) {
          const entryMatch = trimmed.match(/^([A-Z][A-Z0-9_]*)\s*(?:\([^)]*\))?\s*([,;])/)
          if (entryMatch) {
            const [, entryName, sep] = entryMatch
            pushSymbol({
              name: topScope.name + '.' + entryName,
              owner: topScope.name,
              kind: 'case',
              file: relPath,
              line: i + 1,
              lastLine: i + 1,
              signature: entryName,
              prose,
            })
            if (sep === ';') topScope.pastEnumSemicolon = true
            depth += countBraces(line)
            while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
            continue
          }
        }

        if (/^companion\s+object\b/.test(trimmed)) {
          const before = depth
          const delta = countBraces(line)
          depth += delta
          if (delta > 0) {
            scopeStack.push({ name: topScope.name, bodyDepth: before + 1, kind: 'companion', isCompanion: true })
          }
          continue
        }

        // Nested public classes/data classes/objects inside sealed classes (e.g. Resource.Text, CollationData.Default).
        if (topScope.kind === 'sealed-class' && !topScope.isCompanion) {
          const nestedMatch = trimmed.match(/^(?:(?:public|data|sealed)\s+)*(class|object)\s+([A-Za-z_]\w*)/)
          if (nestedMatch) {
            const [, nestedKeyword, nestedName] = nestedMatch
            const { rawLines, signature, lastLine } = collectDeclaration(lines, i)
            const cleanNested = nestedKeyword === 'class'
              ? parseClassHeader(nestedName, rawLines, i + 1, relPath).cleanSig
              : signature
            pushSymbol({
              name: topScope.name + '.' + nestedName,
              owner: topScope.name,
              kind: nestedKeyword === 'object' ? 'case' : 'case',
              file: relPath,
              line: i + 1,
              lastLine,
              signature: cleanNested,
              prose,
            })
            for (let k = i; k < lastLine; k++) depth += countBraces(lines[k])
            i = lastLine - 1
            while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
            continue
          }
        }

        const funMatch = trimmed.match(/^(?:(?:public|override|open|operator|infix|suspend)\s+)*fun\s+(?:<[^>]+>\s+)?([A-Za-z_]\w*)\s*\(/)
        const propMatch = trimmed.match(/^(?:(?:public|override|open|const)\s+)*(?:val|var)\s+([A-Za-z_]\w*)\b/)
        const ctorMatch = trimmed.match(/^(?:public\s+)?constructor\s*\(/)
        if (funMatch) {
          const { signature, lastLine } = collectDeclaration(lines, i)
          pushSymbol({
            name: topScope.name + '.' + funMatch[1],
            owner: topScope.name,
            kind: 'method',
            file: relPath,
            line: i + 1,
            lastLine,
            signature,
            prose,
          })
          for (let k = i; k < lastLine; k++) depth += countBraces(lines[k])
          i = lastLine - 1
          while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
          continue
        } else if (ctorMatch) {
          const { signature, lastLine } = collectDeclaration(lines, i)
          pushSymbol({
            name: topScope.name + '.constructor',
            owner: topScope.name,
            kind: 'method',
            file: relPath,
            line: i + 1,
            lastLine,
            signature,
            prose,
          })
          for (let k = i; k < lastLine; k++) depth += countBraces(lines[k])
          i = lastLine - 1
          while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
          continue
        } else if (propMatch && !trimmed.startsWith('override fun')) {
          const { signature, lastLine } = collectDeclaration(lines, i)
          pushSymbol({
            name: topScope.name + '.' + propMatch[1],
            owner: topScope.name,
            kind: 'property',
            file: relPath,
            line: i + 1,
            lastLine,
            signature,
            prose,
          })
          for (let k = i; k < lastLine; k++) depth += countBraces(lines[k])
          i = lastLine - 1
          while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
          continue
        }
      }

      depth += countBraces(line)
      while (scopeStack.length && depth < scopeStack.at(-1).bodyDepth) scopeStack.pop()
    }
  }

  return symbols
}
