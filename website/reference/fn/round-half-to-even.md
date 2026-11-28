---
title: fn:round-half-to-even
outline: [2, 3]
---

# fn:round-half-to-even

<span class="ref-badge ref-complete">Complete</span>

Rounds a number to a given number of decimal places, sending a value exactly halfway to the neighbour whose last digit is even (banker's rounding).

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on numeric values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-round-half-to-even)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:round-half-to-even($value as xs:numeric?, $precision as xs:integer? := 0) as xs:numeric?
```

## When to use it

Use it when many rounded values are summed, as in invoices and statistics: rounding halves to even does not push the total up the way always rounding halves up does. It is the same as `round($v, $precision, "half-to-even")`.

## Examples

### Halves go to the even neighbour

```xquery
round-half-to-even(2.5), round-half-to-even(3.5), round-half-to-even(-2.5)
```

sxml prints:

```text
2
4
-2
```

### Decimal places, and tens with a negative precision

```xquery
round-half-to-even(2.345, 2), round-half-to-even(12350, -2)
```

sxml prints:

```text
2.34
12400
```

### A double is rarely exactly halfway

```xquery
round-half-to-even(35.425, 2), round-half-to-even(35.425e0, 2)
```

sxml prints:

```text
35.42
3.542e1
```

## Notes

- Only an exact half is rounded to even. The double `35.425e0` is 35.42499...; it rounds down for that reason, not because 2 is even. Keep values in `xs:decimal` for predictable results.

## Conformance

- **W3C QT4 test suite** (`fn-round-half-to-even`): 145 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:round](/reference/fn/round), [fn:floor](/reference/fn/floor), [fn:ceiling](/reference/fn/ceiling), [fn:format-number](/reference/fn/format-number)
