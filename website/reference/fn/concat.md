---
title: fn:concat
outline: [2, 3]
---

# fn:concat

<span class="ref-badge ref-complete">Complete</span>

Joins the string values of its arguments, in order, into one string; numbers, dates and nodes are converted to strings, and empty arguments add nothing.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-concat)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:concat($values as xs:anyAtomicType* := ()) as xs:string
```

## When to use it

The `||` operator does the same for two operands and reads better in most expressions: `$first || " " || $last`. To join the items of one sequence with a separator, use `string-join`.

## Examples

### Mixed types, an empty argument

```xquery
concat("Order ", 42, (), " of ", xs:date("2026-11-28"))
```

sxml prints:

```text
"Order 42 of 2026-11-28"
```

### Node values are atomized

With this document as the context item:

```xml
<name><first>Ada</first><last>Lovelace</last></name>
```

```xquery
concat(/name/first, " ", /name/last)
```

sxml prints:

```text
"Ada Lovelace"
```

### In 4.0 an argument may be a sequence

```xquery
concat(("a", "b"), "c"), concat()
```

sxml prints:

```text
"abc"
""
```

## Notes

- Items of a sequence argument are joined with nothing between them; `concat((1, 2, 3))` is `"123"`. Use `string-join` when you need a separator.

## Conformance

- **W3C QT4 test suite** (`fn-concat`, `op-bang`, `op-concat`): 220 passed, 0 failed, 0 errors, 8 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[fn:string-join](/reference/fn/string-join), [fn:string](/reference/fn/string), [fn:substring](/reference/fn/substring)
