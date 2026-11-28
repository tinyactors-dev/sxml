---
title: math:sinh
outline: [2, 3]
---

# math:sinh

<span class="ref-badge ref-complete">Complete</span>

Returns the hyperbolic sine of a number, (e^x - e^-x) / 2.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-sinh)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:sinh($value as xs:double?) as xs:double?
```

## When to use it

It appears in physics and in some map projections (Mercator's inverse uses `math:sinh`). It is odd: `math:sinh(-$x)` is `-math:sinh($x)`.

## Examples

```xquery
math:sinh(0), math:sinh(-1) eq -math:sinh(1)
```

sxml prints:

```text
0.0e0
true()
```

### The definition, checked

```xquery
round(math:sinh(1), 12) eq round((math:exp(1) - math:exp(-1)) div 2, 12)
```

sxml prints:

```text
true()
```

### It overflows to infinity for large arguments

```xquery
math:sinh(1000), math:sinh(-1000)
```

sxml prints:

```text
INF
-INF
```

## Conformance

- **W3C QT4 test suite** (`math-sinh`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

## See also

[math:cosh](/reference/math/cosh), [math:tanh](/reference/math/tanh), [math:exp](/reference/math/exp), [math:sin](/reference/math/sin)
