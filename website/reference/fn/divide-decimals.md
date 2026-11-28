---
title: fn:divide-decimals
outline: [2, 3]
---

# fn:divide-decimals

<span class="ref-badge ref-complete">Complete</span>

Divides two decimals and returns a map with the `quotient`, truncated toward zero at the given number of decimal places, and the exact `remainder` left over.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Decimal division](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-divide-decimals)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:divide-decimals(
  $value as xs:decimal,
  $divisor as xs:decimal,
  $precision as xs:integer? := 0
) as fn:division-record
```

## When to use it

Use it for money and quantities where nothing may be lost, such as splitting an amount into equal shares and knowing what is left to distribute. `div` rounds to sxml's decimal precision and throws the rest away; `idiv` and `mod` give the same pair, but only for whole quotients.

## Examples

### Whole quotient and remainder

```xquery
divide-decimals(10, 3)
```

sxml prints:

```text
{"quotient":3,"remainder":1}
```

### Splitting 100.00 into three shares to the cent

```xquery
divide-decimals(100.00, 3, 2)
```

sxml prints:

```text
{"quotient":33.33,"remainder":0.01}
```

### A negative precision truncates to tens, hundreds, thousands

```xquery
divide-decimals(150862, 7, -3)
```

sxml prints:

```text
{"quotient":21000,"remainder":3862}
```

```xquery
divide-decimals(1, 0)
```

raises `err:FOAR0001`.

## Notes

- The quotient is truncated, never rounded up, and the remainder has the sign of the dividend: `divide-decimals(-10, 3)` is `{ "quotient": -3, "remainder": -1 }`.

## Conformance

- **W3C QT4 test suite** (`fn-divide-decimals`): 21 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[fn:round](/reference/fn/round), [fn:floor](/reference/fn/floor), [fn:abs](/reference/fn/abs)
