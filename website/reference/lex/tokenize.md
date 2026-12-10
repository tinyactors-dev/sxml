---
title: lex:tokenize
outline: [2, 3]
---

# lex:tokenize

<span class="ref-badge ref-complete">Complete</span>

Batch-tokenizes a string with a compiled lexer from `lex:compile`, supporting options for mode, starting offset, positions, stop-kind, and XML output.

- **Defined by:** [sxml: lexical scanning](/book/lex) (an sxml extension)
- **Namespace:** `urn:sxml:lex`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
lex:tokenize($lexer as map(*), $text as xs:string, $options as map(*)?) as item()*
```

## When to use it

Use `lex:tokenize` when you need optional settings such as `positions: true()`, `format: "xml"`, `start`, `mode`, or `stop-kind`. For default options, `$lexer?tokenize($text)` is an equivalent shorthand.

## Examples

### Tokenizing with 1-based positions

```xquery
let $lexer := lex:compile({
  "rules": [
    { "kind": "ws", "pattern": "[ \t\r\n]+", "skip": true() },
    { "kind": "ident", "pattern": "[A-Za-z_][A-Za-z0-9_]*" },
    { "kind": "num", "pattern": "[0-9]+" }
  ]
})
return lex:tokenize($lexer, "x 42", { "positions": true() }) ! (?kind || "@" || ?line || ":" || ?column)
```

sxml prints:

```text
"ident@1:1"
"num@1:3"
```

### Emitting tokens as an XML document

```xquery
let $lexer := lex:compile({
  "rules": [
    { "kind": "ws", "pattern": " +", "skip": true() },
    { "kind": "word", "pattern": "[a-z]+" }
  ]
})
return lex:tokenize($lexer, "one two", { "format": "xml" })/tokens/token/string()
```

sxml prints:

```text
"one"
"two"
```

## Notes

- Options: `mode` (initial mode name) or `mode-stack` (array or non-empty sequence of mode names, bottom to top; mutually exclusive with `mode`), `start` (1-based codepoint offset, default `1`), `positions` (adds `offset`, `line`, `column`, default `false()`), `format` (`"records"` or `"xml"`, default `"records"`), and `stop-kind` (stops after matching the given token kind).

## Conformance


## See also

[lex:compile](/reference/lex/compile), [lex:next](/reference/lex/next), [lex:scan-until](/reference/lex/scan-until)
