---
title: fn:floor
outline: [2, 3]
---

# fn:floor

<span class="ref-badge ref-complete">Complete</span>

Rounds a number down to the nearest whole number, toward negative infinity, keeping its numeric type.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on numeric values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-floor)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:floor($value as xs:numeric?) as xs:numeric?
```

## When to use it

Use it for whole units completed, such as full boxes from a stock count: `floor($items div 12)`. For integers alone, `idiv` gives the same for positive numbers without leaving decimals; for a number of decimal places, use `round($v, $places, "floor")`.

## Examples

### Down means toward negative infinity

```xquery
floor(1.7), floor(-1.2), floor(4)
```

sxml prints:

```text
1
-2
4
```

### Untyped input becomes xs:double

With this document as the context item:

```xml
<stock>27.9</stock>
```

```xquery
floor(/stock)
```

sxml prints:

```text
2.7e1
```

### Special doubles stay as they are

```xquery
floor(xs:double("NaN")), floor(xs:double("-INF"))
```

sxml prints:

```text
NaN
-INF
```

## Notes

- `floor` and `idiv` differ for negative numbers: `floor(-7 div 2)` is -4, while `-7 idiv 2` truncates toward zero to -3.
- The result has the argument's type: `floor(2.7)` is the `xs:decimal` 2, not an `xs:integer`.

## Conformance

- **W3C QT4 test suite** (`fn-floor`): 88 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:ceiling](/reference/fn/ceiling), [fn:round](/reference/fn/round), [fn:round-half-to-even](/reference/fn/round-half-to-even), [fn:divide-decimals](/reference/fn/divide-decimals)
