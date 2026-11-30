export type CodeColor = 'tag' | 'attribute' | 'string' | 'comment' | 'punctuation' | 'entity'
export type CodeToken = { text: string; color?: CodeColor }

const ncName = String.raw`[\p{L}\p{Nl}_][\p{L}\p{Nl}\p{N}\p{M}_.\-\u00b7\u203f\u2040]*`
const qName = String.raw`(?:Q\{[^{}]*\}(?:${ncName}|\*)|\*:${ncName}|${ncName}(?::(?:${ncName}|\*))?)`
const keywords = new Set(
  'and or div idiv mod eq ne lt le gt ge is to union intersect except instance of treat as cast castable if then else for let in return some every satisfies switch typeswitch case default otherwise'.split(' ')
)
const control = new Set('if switch typeswitch in return then else satisfies'.split(' '))

export function highlightXPath(code: string): CodeToken[] {
  const pattern = new RegExp(
    String.raw`\(:|"(?:""|[^"])*(?:"|$)|'(?:''|[^'])*(?:'|$)|[$@]?${qName}|(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?|\s+|//|::|:=|=>|!!|\|\||!=|<=|>=|<<|>>|\.\.|\S`,
    'gu'
  )
  const comments = /\(:|:\)/g
  const following = /\s*(::|\(|#)/y
  const tokens: CodeToken[] = []
  let previous = ''
  let match: RegExpExecArray | null

  while ((match = pattern.exec(code))) {
    const text = match[0]
    let color: CodeColor | undefined
    if (text === '(:') {
      let depth = 1
      comments.lastIndex = pattern.lastIndex
      let delimiter: RegExpExecArray | null
      while (depth && (delimiter = comments.exec(code))) depth += delimiter[0] === '(:' ? 1 : -1
      pattern.lastIndex = depth ? code.length : comments.lastIndex
      tokens.push({ text: code.slice(match.index, pattern.lastIndex), color: 'comment' })
      continue
    }

    if (/^\s/u.test(text)) {
      tokens.push({ text })
      continue
    }

    if (text[0] === '"' || text[0] === "'") color = 'string'
    else if (/^(?:\d|\.\d)/.test(text)) color = 'entity'
    else if (/^[$@]./u.test(text) || previous === '@') color = 'attribute'
    else if (/^[\p{L}_]|^\*:/u.test(text)) {
      following.lastIndex = pattern.lastIndex
      const next = following.exec(code)?.[1]
      const namedStep = ['/', '//', '::'].includes(previous)
      if (next === '::') color = 'entity'
      else if ((next === '(' || next === '#') && !control.has(text)) color = 'attribute'
      else color = !namedStep && keywords.has(text) ? 'entity' : 'tag'
    } else color = 'punctuation'
    tokens.push({ text, color })
    previous = text
  }

  return tokens
}
