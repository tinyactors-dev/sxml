---
title: math:e
outline: [2, 3]
---

# math:e

<span class="ref-badge ref-complete">Complete</span>

Returns Euler's number e, the base of the natural logarithm, as the closest `xs:double`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-e)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:e() as xs:double
```

## When to use it

You rarely need the constant itself: `math:exp($x)` is e to the power `$x`, and `math:log` is the logarithm to base e.

## Examples

```xquery
math:e()
```

sxml prints:

```text
2.718281828459045e0
```

### The same value as exp(1) and the inverse of log

```xquery
math:e() eq math:exp(1), math:log(math:e())
```

sxml prints:

```text
true()
1.0e0
```

## Conformance

- **W3C QT4 test suite** (`math-e`): 5 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[math:exp](/reference/math/exp), [math:log](/reference/math/log), [math:pi](/reference/math/pi)
