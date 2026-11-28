---
title: tree-sitter:languages
outline: [2, 3]
---

# tree-sitter:languages

<span class="ref-badge ref-complete">Complete</span>

Returns the names of the programming languages `tree-sitter:parse` can read, sorted and each once: the grammars built into sxml and any added when sxml runs.

- **Defined by:** [sxml: source code as XML](https://sxml.tinyactors.dev/book/source-code.html) (an sxml extension)
- **Namespace:** `urn:sxml:tree-sitter`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
tree-sitter:languages() as xs:string*
```

## When to use it

Use it to check that a language is there before parsing, or to pick a language from a file extension at run time. The names are the ones `tree-sitter:parse` takes as its second argument.

## Examples

### Testing for a language

```xquery
"python" = tree-sitter:languages()
```

sxml prints:

```text
true()
```

### The built-in grammars

```xquery
tree-sitter:languages()
```

sxml prints:

```text
"c"
"css"
"go"
"html"
"javascript"
"json"
"markdown"
"markdown_inline"
"python"
"tsx"
"typescript"
```

## Notes

- JSX is part of `javascript`; TSX has a grammar of its own, `tsx`. `markdown_inline` is the grammar of the text inside Markdown blocks.
- A grammar loaded at run time (the `sxml` command's `--code-language` option) is listed too, so the list depends on how sxml was started.

## Conformance


## See also

[tree-sitter:parse](/reference/tree-sitter/parse)
