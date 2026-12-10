---
title: lex:compile
outline: [2, 3]
---

# lex:compile

<span class="ref-badge ref-complete">Complete</span>

Compiles declarative multi-mode regular expression rules into a byte-equivalence-class DFA lexer record with `tokenize`, `next`, and `scan-until` functions.

- **Defined by:** [sxml: lexical scanning](/book/lex) (an sxml extension)
- **Namespace:** `urn:sxml:lex`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
lex:compile($spec as map(*)) as map(xs:string, function(*))
```

## When to use it

Use it for custom language lexers, template engines, macro expanders, and symbol rewriters where backtracking regex alternations or character-by-character XQuery scanning are slow. Compile once and reuse across many inputs.

## Examples

### Tokenizing identifiers and numbers

```xquery
let $lexer := lex:compile({
  "rules": [
    { "kind": "ws", "pattern": "[ \t\r\n]+", "skip": true() },
    { "kind": "ident", "pattern": "[A-Za-z_][A-Za-z0-9_]*" },
    { "kind": "num", "pattern": "[0-9]+" },
    { "kind": "op", "pattern": "[+=-]" }
  ]
})
return $lexer?tokenize("x = 42 + y") ! (?kind || ":" || ?value)
```

sxml prints:

```text
"ident:x"
"op:="
"num:42"
"op:+"
"ident:y"
```

### Skipping inert text until a trigger token

```xquery
let $lexer := lex:compile({
  "rules": [
    { "kind": "comment", "pattern": "/\*[^*]*\*+(?:[^/*][^*]*\*+)*/", "emit": " " },
    { "kind": "string", "pattern": """(?:[^""\\]|\\.)*""" },
    { "kind": "ident", "pattern": "[A-Za-z_][A-Za-z0-9_]*" },
    { "kind": "other", "pattern": "[^A-Za-z_""/]+|." }
  ]
})
let $step := $lexer?scan-until("int/*c*/a = ""MAX""; int b = MAX;", 1, { "ident": { "MAX": true() } })
return ($step?passthrough, $step?token?value)
```

sxml prints:

```text
"int a = ""MAX""; int b = "
"MAX"
```

## Notes

- Each rule accepts `kind`, `pattern`, and optional `skip`, `emit`, `bol` (beginning-of-line), and one mode transition (`goto`, `push`, or `pop`). Matching uses maximal munch with first-rule tie-breaking.
- `tokenize` accepts `start`, `mode` or `mode-stack`, `stop-kind`, `positions` (adds `offset`, `line`, `column`), and `format` (`"records"` or `"xml"`). `next` accepts `mode` or `mode-stack`, and `scan-until` accepts `mode` or `mode-stack` and `collect` (`false()` skips regions without building `passthrough`). Both `next` and `scan-until` return the active `mode` and full `mode-stack` (bottom to top) so nested `push`/`pop` states carry across calls.
- In a stylesheet, declare `xmlns:lex="urn:sxml:lex"`.

## Conformance


## See also

[lex:tokenize](/reference/lex/tokenize), [lex:next](/reference/lex/next), [lex:scan-until](/reference/lex/scan-until), [fn:regex](/reference/fn/regex), [tree-sitter:parse](/reference/tree-sitter/parse)
