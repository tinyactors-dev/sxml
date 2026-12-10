---
title: lex:next
outline: [2, 3]
---

# lex:next

<span class="ref-badge ref-complete">Complete</span>

Matches a single non-skipped token at a 1-based codepoint offset using a compiled lexer from `lex:compile`, returning `()` at end of input.

- **Defined by:** [sxml: lexical scanning](/book/lex) (an sxml extension)
- **Namespace:** `urn:sxml:lex`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
lex:next(
  $lexer as map(*),
  $text as xs:string,
  $offset as xs:integer,
  $options as map(*)?
) as map(*)?
```

## When to use it

Use `lex:next` for streaming or parser-driven cursor stepping where each step inspects the token and advances to `?next-offset` with `{ "mode-stack": ?mode-stack }` (or `?mode` for single-mode lexers). For default options, `$lexer?next($text, $offset)` is an equivalent shorthand.

## Examples

### Stepping through tokens with an explicit cursor

```xquery
let $lexer := lex:compile({
  "rules": [
    { "kind": "ws", "pattern": "[ \t]+", "skip": true() },
    { "kind": "ident", "pattern": "[A-Za-z_]+" },
    { "kind": "num", "pattern": "[0-9]+" }
  ]
})
let $first := lex:next($lexer, "foo 99", 1)
let $second := lex:next($lexer, "foo 99", $first?next-offset)
return ($first?value, $second?value)
```

sxml prints:

```text
"foo"
"99"
```

### Preserving a nested mode stack across steps

```xquery
let $lexer := lex:compile({
  "modes": {
    "default": [
      { "kind": "str-open", "pattern": """", "push": "string" },
      { "kind": "ident", "pattern": "[a-z]+" }
    ],
    "string": [
      { "kind": "interp-open", "pattern": "\$\{", "push": "interp" },
      { "kind": "str-close", "pattern": """", "pop": true() },
      { "kind": "text", "pattern": "[^""$]+" }
    ],
    "interp": [
      { "kind": "interp-close", "pattern": "\}", "pop": true() },
      { "kind": "ident", "pattern": "[a-z]+" }
    ]
  }
})
let $text := """hi ${x}!"""
let $s1 := lex:next($lexer, $text, 1)
let $s2 := lex:next($lexer, $text, $s1?next-offset, { "mode-stack": $s1?mode-stack })
let $s3 := lex:next($lexer, $text, $s2?next-offset, { "mode-stack": $s2?mode-stack })
let $s4 := lex:next($lexer, $text, $s3?next-offset, { "mode-stack": $s3?mode-stack })
let $s5 := lex:next($lexer, $text, $s4?next-offset, { "mode-stack": $s4?mode-stack })
let $s6 := lex:next($lexer, $text, $s5?next-offset, { "mode-stack": $s5?mode-stack })
return ($s3?mode-stack?*, "->", $s5?mode, $s6?value)
```

sxml prints:

```text
"default"
"string"
"interp"
"->"
"string"
"!"
```

## Notes

- Options: `mode` (initial mode name) or `mode-stack` (array or non-empty sequence of mode names, bottom to top; mutually exclusive with `mode`). Returns a record with `kind`, `value`, `offset`, `next-offset`, `mode`, and `mode-stack` (`array(xs:string)`), or `()` when `$offset` is at or past end of input (or only skipped tokens remain).

## Conformance


## See also

[lex:compile](/reference/lex/compile), [lex:tokenize](/reference/lex/tokenize), [lex:scan-until](/reference/lex/scan-until)
