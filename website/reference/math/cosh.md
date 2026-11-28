---
title: math:cosh
outline: [2, 3]
---

# math:cosh

<span class="ref-badge ref-complete">Complete</span>

Returns the hyperbolic cosine of a number, (e^x + e^-x) / 2.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-cosh)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:cosh($value as xs:double?) as xs:double?
```

## When to use it

It appears in the shape of a hanging cable (the catenary) and in some statistical and physics formulas. It is even, so `math:cosh(-$x)` equals `math:cosh($x)`, and it is never below 1.

## Examples

```xquery
math:cosh(0), math:cosh(-1) eq math:cosh(1)
```

sxml prints:

```text
1.0e0
true()
```

### The definition, checked

```xquery
round(math:cosh(1), 12) eq round((math:exp(1) + math:exp(-1)) div 2, 12)
```

sxml prints:

```text
true()
```

### It overflows to infinity for large arguments

```xquery
math:cosh(1000)
```

sxml prints:

```text
INF
```

## Conformance

- **W3C QT4 test suite** (`math-cosh`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 1 not run here

## See also

[math:sinh](/reference/math/sinh), [math:tanh](/reference/math/tanh), [math:exp](/reference/math/exp), [math:cos](/reference/math/cos)
