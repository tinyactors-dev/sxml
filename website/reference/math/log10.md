---
title: math:log10
outline: [2, 3]
---

# math:log10

<span class="ref-badge ref-complete">Complete</span>

Returns the base-10 logarithm of a number.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-log10)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:log10($value as xs:double?) as xs:double?
```

## When to use it

Use it for orders of magnitude, such as the number of digits of a positive integer, `floor(math:log10($n)) + 1`, or for choosing the step of a chart axis.

## Examples

```xquery
math:log10(1000), math:log10(0.001)
```

sxml prints:

```text
3.0e0
-3.0e0
```

### Digits of an integer

```xquery
floor(math:log10(98765)) + 1
```

sxml prints:

```text
5.0e0
```

### Zero and negative numbers

```xquery
math:log10(0), math:log10(-10)
```

sxml prints:

```text
-INF
NaN
```

## Notes

- Zero gives negative infinity and a negative number NaN, not an error.

## Conformance

- **W3C QT4 test suite** (`math-log10`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here

## See also

[math:exp10](/reference/math/exp10), [math:log](/reference/math/log), [math:pow](/reference/math/pow)
