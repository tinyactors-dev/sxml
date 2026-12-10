---
title: lex:next
outline: [2, 3]
---

# lex:next

<span class="ref-badge ref-complete">Complete</span>

Matches a single non-skipped token at a 1-based codepoint offset using a compiled lexer from `lex:compile`, returning `()` at end of input.

- **Defined by:** [sxml: lexical scanning](https://sxml.tinyactors.dev/book/lex.html) (an sxml extension)
- **Namespace:** `urn:sxml:lex`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
lex:next(
  $lexer as map(*),
  $text as xs:string,
  $offset as xs:integer,
  $mode as xs:string?
) as map(*)?
```

## When to use it

Use `lex:next` for streaming or parser-driven cursor stepping where each step inspects the token and advances to `?next-offset` in `?mode`. For the initial mode, `$lexer?next($text, $offset)` is an equivalent shorthand.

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

## Notes

- Returns a record with `kind`, `value`, `offset`, `next-offset`, and `mode`, or `()` when `$offset` is at or past end of input (or only skipped tokens remain).

## Conformance


## See also

[lex:compile](/reference/lex/compile), [lex:tokenize](/reference/lex/tokenize), [lex:scan-until](/reference/lex/scan-until)
