---
title: fn:regex
outline: [2, 3]
---

# fn:regex

<span class="ref-badge ref-complete">Complete</span>

Checks a regular expression and its flags once and returns a record of functions that apply it: `matches`, `replace`, `tokenize`, `analyze-string` and `matching-segments`, plus its `pattern` and `flags`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions using regular expressions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-regex)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:regex($pattern as xs:string, $flags as xs:string? := "") as fn:compiled-regex-record
```

## When to use it

Use it when one pattern is applied to many strings, or passed around as a value: the pattern is checked when `regex` is called, and the functions take only the string (and, for `replace`, the replacement).

## Examples

### Filtering with a compiled pattern

```xquery
let $r := regex("^a.*a$") return ("alpha", "beta", "delta")[$r?matches(.)]
```

sxml prints:

```text
"alpha"
```

### Replacing with a function

```xquery
let $r := regex("[0-9]+") return ("Chapter 1", "Appendix 12") ! $r?replace(., fn { . + 1 })
```

sxml prints:

```text
"Chapter 2"
"Appendix 13"
```

### Flags are given once

```xquery
let $r := regex(",\s*and\s+|,\s*", "i") return $r?tokenize("red, green, AND blue")
```

sxml prints:

```text
"red"
"green"
"blue"
```

### An invalid pattern fails at once

```xquery
regex("(")
```

raises `err:FORX0002`.

## Notes

- `?pattern` and `?flags` give back the arguments, so code that receives a compiled pattern can still show or log it.

## Conformance

- **W3C QT4 test suite** (`fn-regex`): 30 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:matches](/reference/fn/matches), [fn:replace](/reference/fn/replace), [fn:tokenize](/reference/fn/tokenize), [fn:matching-segments](/reference/fn/matching-segments), [fn:analyze-string](/reference/fn/analyze-string)
