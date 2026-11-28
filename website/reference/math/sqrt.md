---
title: math:sqrt
outline: [2, 3]
---

# math:sqrt

<span class="ref-badge ref-complete">Complete</span>

Returns the non-negative square root of a number as an `xs:double`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-sqrt)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:sqrt($value as xs:double?) as xs:double?
```

## When to use it

Use it for distances, `math:sqrt($dx * $dx + $dy * $dy)`, and standard deviations. Other roots are `math:pow($x, 1 div $n)`.

## Examples

```xquery
math:sqrt(16), math:sqrt(2)
```

sxml prints:

```text
4.0e0
1.4142135623730951e0
```

### The distance between two points

```xquery
let $dx := 3, $dy := 4 return math:sqrt($dx * $dx + $dy * $dy)
```

sxml prints:

```text
5.0e0
```

### A negative number has no real root

```xquery
math:sqrt(-1)
```

sxml prints:

```text
NaN
```

## Notes

- The result is a double: `math:sqrt(2) * math:sqrt(2)` is 2.0000000000000004, so compare with a tolerance. A string is not accepted (`math:sqrt("4")` raises `XPTY0004`), but untyped text from a document is converted.

## Conformance

- **W3C QT4 test suite** (`math-sqrt`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here

## See also

[math:pow](/reference/math/pow), [math:exp](/reference/math/exp), [math:log](/reference/math/log)
