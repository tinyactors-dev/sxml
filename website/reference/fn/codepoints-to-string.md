---
title: fn:codepoints-to-string
outline: [2, 3]
---

# fn:codepoints-to-string

<span class="ref-badge ref-complete">Complete</span>

Builds a string from a sequence of Unicode codepoints, the inverse of `string-to-codepoints`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-codepoints-to-string)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:codepoints-to-string($values as xs:integer*) as xs:string
```

## When to use it

Use it together with `string-to-codepoints` for arithmetic on characters, such as a Caesar shift or a check digit. For a single character written as a constant, `char` is more readable.

## Examples

### Codepoints to text

```xquery
codepoints-to-string((72, 105, 0x1F600))
```

sxml prints:

```text
"Hi😀"
```

### Arithmetic on characters

```xquery
codepoints-to-string(string-to-codepoints("abc") ! (. - 32))
```

sxml prints:

```text
"ABC"
```

### No codepoints, the empty string

```xquery
codepoints-to-string(())
```

sxml prints:

```text
""
```

### Not a character

```xquery
codepoints-to-string((0, 0xD800))
```

raises `err:FOCH0001`.

## Notes

- Any integer that is not an XML 1.1 character raises `FOCH0001`: zero and negative numbers, surrogates (`0xD800` to `0xDFFF`), `0xFFFE`, `0xFFFF` and values past `0x10FFFF`.

## Conformance

- **W3C QT4 test suite** (`fn-codepoints-to-string`): 100 passed, 0 failed, 0 errors, 10 not run
- **The specification's examples:** 3 passed, 0 failed, 1 not run here

## See also

[fn:string-to-codepoints](/reference/fn/string-to-codepoints), [fn:char](/reference/fn/char), [fn:characters](/reference/fn/characters)
