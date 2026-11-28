---
title: fn:trim-space
outline: [2, 3]
---

# fn:trim-space

<span class="ref-badge ref-complete">Complete</span>

Removes whitespace from the start, the end or both ends of a string, leaving the whitespace between other characters as it is.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-trim-space)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:trim-space(
  $value as xs:anyAtomicType? := fn:string(.),
  $options as map(*)? := {}
) as xs:string
```

## When to use it

Use it where inner spacing matters, such as code, addresses or preformatted lines, and only the surrounding whitespace should go. To also collapse inner runs, use `normalize-space`.

## Examples

### Both ends by default, inner spaces kept

```xquery
trim-space("  Albert  Camus  ")
```

sxml prints:

```text
"Albert  Camus"
```

### One side only

```xquery
trim-space("  x  ", { "side": "start" }) || "|", trim-space("  x  ", { "side": "end" }) || "|"
```

sxml prints:

```text
"x  |"
"  x|"
```

### A non-breaking space is not whitespace

```xquery
trim-space(char("nbsp") || "x ") => string-to-codepoints()
```

sxml prints:

```text
160
120
```

## Notes

- The empty sequence gives `""`. With no argument the function trims the string value of the context item.

## Conformance

- **W3C QT4 test suite** (`fn-trim-space`): 37 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:normalize-space](/reference/fn/normalize-space), [fn:replace](/reference/fn/replace), [fn:string](/reference/fn/string)
