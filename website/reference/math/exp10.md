---
title: math:exp10
outline: [2, 3]
---

# math:exp10

<span class="ref-badge ref-complete">Complete</span>

Returns 10 raised to the given power, which may be negative or fractional; the inverse of `math:log10`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-exp10)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:exp10($value as xs:double?) as xs:double?
```

## When to use it

Use it for scales in powers of ten, such as decibels or orders of magnitude: `math:exp10($db div 10)` turns decibels into a power ratio.

## Examples

```xquery
math:exp10(2), math:exp10(-1), math:exp10(0)
```

sxml prints:

```text
1.0e2
1.0e-1
1.0e0
```

### A fractional power: the square root of 10

```xquery
math:exp10(0.5) eq math:sqrt(10)
```

sxml prints:

```text
true()
```

### Undoing log10

```xquery
math:exp10(math:log10(1000))
```

sxml prints:

```text
1.0e3
```

## Notes

- The result is an `xs:double` even for whole powers: `math:exp10(2)` is not an `xs:integer`, and adaptive output shows it as `1.0e2`. Write `xs:integer(math:exp10(2))` or use `10 * 10` when you need an integer.

## Conformance

- **W3C QT4 test suite** (`math-exp10`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[math:log10](/reference/math/log10), [math:exp](/reference/math/exp), [math:pow](/reference/math/pow)
