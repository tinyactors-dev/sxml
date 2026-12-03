import type { CodeColor, CodeToken } from './highlight-xpath'

export function highlightXml(xml: string): CodeToken[] {
  const markup = /<!--[\s\S]*?(?:-->|$)|<!\[CDATA\[[\s\S]*?(?:\]\]>|$)|<\?[\s\S]*?(?:\?>|$)|<![A-Za-z]+|<\/?[^\s<>=/"'?]+|&[^\s<&;]+;/g
  const attributes = /\s+|\/?>|"[^"]*(?:"|$)|'[^']*(?:'|$)|[^\s<>=/"'?]+|[=/?]/gy
  const result: CodeToken[] = []
  let cursor = 0
  let match: RegExpExecArray | null

  while ((match = markup.exec(xml))) {
    const text = match[0]
    if (match.index > cursor) result.push({ text: xml.slice(cursor, match.index) })
    cursor = markup.lastIndex

    if (text.startsWith('<!--') || text.startsWith('<?')) {
      result.push({ text, color: 'comment' })
    } else if (text.startsWith('<![')) {
      result.push({ text, color: 'string' })
    } else if (text.startsWith('&')) {
      result.push({ text, color: 'entity' })
    } else {
      result.push({ text, color: 'tag' })
      attributes.lastIndex = cursor
      let attribute: RegExpExecArray | null
      while ((attribute = attributes.exec(xml))) {
        const text = attribute[0]
        cursor = attributes.lastIndex
        let color: CodeColor | undefined
        if (text.startsWith('"') || text.startsWith("'")) color = 'string'
        else if (/^[=/>?]/.test(text)) color = 'punctuation'
        else if (!/^\s/.test(text)) color = 'attribute'
        result.push({ text, color })
        if (text.endsWith('>') && color === 'punctuation') break
      }
      markup.lastIndex = cursor
    }
  }

  if (cursor < xml.length) result.push({ text: xml.slice(cursor) })
  return result
}

const typescriptKeywords = new Set(
  'as async await break case catch class const continue default else export extends for from function if import in interface let new of return satisfies static super switch throw try type typeof void while yield'.split(' '),
)

// A lightweight display lexer. The migration itself uses the TypeScript parser.
export function highlightTypeScript(source: string): CodeToken[] {
  const pattern = /\/\/[^\n]*|\/\*[\s\S]*?(?:\*\/|$)|"(?:\\[\s\S]|[^"\\])*"?|'(?:\\[\s\S]|[^'\\])*'?|`(?:\\[\s\S]|[^`\\])*`?|\b\d+(?:\.\d+)?\b|[\p{L}_$][\p{L}\p{N}_$]*|\s+|./gu
  return Array.from(source.matchAll(pattern), ([text]) => {
    let color: CodeColor | undefined
    if (text.startsWith('//') || text.startsWith('/*')) color = 'comment'
    else if (/^["'`]/.test(text)) color = 'string'
    else if (typescriptKeywords.has(text)) color = 'tag'
    else if (/^(?:\d|true$|false$|null$|undefined$)/.test(text)) color = 'entity'
    return { text, color }
  })
}
