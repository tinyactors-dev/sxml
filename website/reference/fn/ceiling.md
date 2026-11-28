---
title: fn:ceiling
outline: [2, 3]
---

# fn:ceiling

<span class="ref-badge ref-complete">Complete</span>

Rounds a number up to the nearest whole number, toward positive infinity, keeping its numeric type.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on numeric values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-ceiling)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:ceiling($value as xs:numeric?) as xs:numeric?
```

## When to use it

Use it to count whole units needed to hold a quantity, as in the number of pages for a list: `ceiling(count($rows) div 20)`. To round to a number of decimal places, use `round($v, $places, "ceiling")`.

## Examples

### Up means toward positive infinity

```xquery
ceiling(1.2), ceiling(-1.8), ceiling(4)
```

sxml prints:

```text
2
-1
4
```

### Pages needed for 45 rows, 20 to a page

```xquery
ceiling(45 div 20)
```

sxml prints:

```text
3
```

```xquery
ceiling("1.5")
```

raises `err:XPTY0004`.

## Notes

- The result has the argument's type: `ceiling(1.2)` is the `xs:decimal` 2, not an `xs:integer`. Cast with `xs:integer(...)` when you need one.
- A value read from an untyped document becomes an `xs:double`, and a double between -1 and 0 rounds up to negative zero: `ceiling(-0.5e0)` prints `-0.0e0`.

## Conformance

- **W3C QT4 test suite** (`fn-ceiling`): 94 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:floor](/reference/fn/floor), [fn:round](/reference/fn/round), [fn:round-half-to-even](/reference/fn/round-half-to-even), [fn:abs](/reference/fn/abs)
