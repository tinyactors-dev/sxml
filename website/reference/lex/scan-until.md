---
title: lex:scan-until
outline: [2, 3]
---

# lex:scan-until

<span class="ref-badge ref-complete">Complete</span>

Advances a compiled lexer at native speed, coalescing non-trigger tokens into a single passthrough string until a trigger token or end of input.

- **Defined by:** [sxml: lexical scanning](https://sxml.tinyactors.dev/book/lex.html) (an sxml extension)
- **Namespace:** `urn:sxml:lex`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
lex:scan-until(
  $lexer as map(*),
  $text as xs:string,
  $offset as xs:integer,
  $triggers as map(*),
  $options as map(*)?
) as map(*)
```

## When to use it

Use `lex:scan-until` for macro expanders, C preprocessors, and template engines that pass large inert regions through unchanged and only enter XQuery on directives or known symbols. Pass `collect: false()` to skip dead regions (such as `#if 0`) without allocating passthrough text.

## Examples

### Stopping on a symbol from a macro table

```xquery
let $lexer := lex:compile({
  "rules": [
    { "kind": "comment", "pattern": "/\*[^*]*\*+(?:[^/*][^*]*\*+)*/", "emit": " " },
    { "kind": "string", "pattern": """(?:[^""\\]|\\.)*""" },
    { "kind": "ident", "pattern": "[A-Za-z_][A-Za-z0-9_]*" },
    { "kind": "other", "pattern": "[^A-Za-z_""/]+|." }
  ]
})
let $step := lex:scan-until($lexer, "int/*c*/x = MAX;", 1, { "ident": { "MAX": 128 } })
return ($step?passthrough, $step?token?value)
```

sxml prints:

```text
"int x = "
"MAX"
```

### Skipping inert text without building passthrough

```xquery
let $lexer := lex:compile({
  "rules": [
    { "kind": "ident", "pattern": "[A-Za-z_]+" },
    { "kind": "other", "pattern": "[^A-Za-z_]+" }
  ]
})
let $step := lex:scan-until($lexer, "ignore all until STOP", 1, { "ident": { "STOP": true() } }, { "collect": false() })
return ($step?passthrough, $step?token?value)
```

sxml prints:

```text
""
"STOP"
```

## Notes

- Each entry in `$triggers` maps a token kind to `true()` (always stop) or a `map(*)` (stop when the token value is a key in that map, probed without allocating strings). Options: `mode` and `collect` (default `true()`).

## Conformance


## See also

[lex:compile](/reference/lex/compile), [lex:tokenize](/reference/lex/tokenize), [lex:next](/reference/lex/next)
