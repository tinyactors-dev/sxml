// Add the first eligible mention of each term to the reading flow. Work on
// Markdown tokens so a term in linked text, source code, or a heading stays intact.
export function glossaryPlugin(markdown, glossary) {
  const aliases = new Map(glossary.flatMap(term => term.aliases.map(alias => [alias, term.id])))
  if (!aliases.size) return
  const escaped = [...aliases.keys()].sort((a, b) => b.length - a.length)
    .map(alias => alias.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'))
  const terms = new RegExp('(?<![\\p{L}\\p{N}_])(?:' + escaped.join('|') + ')(?![\\p{L}\\p{N}_])', 'gu')

  markdown.core.ruler.after('inline', 'sxml-glossary', state => {
    const source = state.env.relativePath ?? ''
    if (!/^(?:guide\/(?!glossary\.md$)|reference\/(?:architecture\/index|xpath|xquery|xsd|xslt)\.md$)/.test(source)) return
    const seen = new Set()
    for (const [index, block] of state.tokens.entries()) {
      if (block.type !== 'inline' || state.tokens[index - 1]?.type === 'heading_open') continue
      let insideLink = false
      block.children = block.children.flatMap(token => {
        if (token.type === 'link_open' || /^<a\b/i.test(token.content) && token.type === 'html_inline') insideLink = true
        if (token.type === 'link_close' || /^<\/a>/i.test(token.content) && token.type === 'html_inline') insideLink = false
        if (token.type !== 'text' || insideLink) return [token]
        const parts = []
        const appendText = content => {
          if (!content) return
          const text = new state.Token('text', '', 0)
          text.content = content
          parts.push(text)
        }
        let offset = 0
        for (const match of token.content.matchAll(terms)) {
          const label = match[0]
          const id = aliases.get(label)
          if (seen.has(id)) continue
          seen.add(id)
          appendText(token.content.slice(offset, match.index))
          const opening = new state.Token('html_inline', '', 0)
          opening.content = '<GlossaryTerm term-id="' + id + '">'
          parts.push(opening)
          appendText(label)
          const closing = new state.Token('html_inline', '', 0)
          closing.content = '</GlossaryTerm>'
          parts.push(closing)
          offset = match.index + label.length
        }
        if (!offset) return [token]
        appendText(token.content.slice(offset))
        return parts
      })
    }
  })
}
