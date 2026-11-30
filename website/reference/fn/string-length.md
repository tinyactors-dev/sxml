---
title: fn:string-length
outline: [2, 3]
---

# fn:string-length

<span class="ref-badge ref-complete">Complete</span>

Returns the number of characters (Unicode codepoints) in a value's string form; with no argument, in the string value of the context item.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-string-length)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:string-length($value as xs:anyAtomicType? := fn:string(.)) as xs:integer
```

## When to use it

Use it for length checks and with `substring`, whose positions count the same characters. To count what a reader sees as characters, use `count(graphemes($s))`; for the size in bytes, encode the string first.

## Examples

### Codepoints, not bytes

```xquery
string-length("héllo"), string-length("😀"), string-length("")
```

sxml prints:

```text
5
1
0
```

### The context item by default

With this document as the context item:

```xml
<codes><code>AB12</code><code>X9</code></codes>
```

```xquery
//code[string-length() gt 3] ! string()
```

sxml prints:

```text
"AB12"
```

### A combining accent is a character of its own

```xquery
string-length("e" || char(0x301)), count(graphemes("e" || char(0x301)))
```

sxml prints:

```text
2
1
```

## Notes

- Other values are converted to strings first: `string-length(123)` is 3, and `string-length(())` is 0.

## Conformance

- **W3C QT4 test suite** (`fn-string-length`): 42 passed, 1 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

::: details Test suite discrepancies

- `fn-string-length/fn-string-length-26` (XQ40, fail). XDM 4.0 §7.4.3.1.3 and §7.6 allow the schema-normalized representation of a typed element. The fixture requires its original whitespace padding.

:::

## See also

[fn:graphemes](/reference/fn/graphemes), [fn:characters](/reference/fn/characters), [fn:substring](/reference/fn/substring), [fn:normalize-unicode](/reference/fn/normalize-unicode)
