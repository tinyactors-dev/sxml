---
title: math:tanh
outline: [2, 3]
---

# math:tanh

<span class="ref-badge ref-complete">Complete</span>

Returns the hyperbolic tangent of a number, `sinh(x) div cosh(x)`, a value between -1 and 1.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-tanh)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:tanh($value as xs:double?) as xs:double?
```

## When to use it

It squashes any number into the range -1 to 1, which is why it is used as an activation function in neural networks and to soften a score.

## Examples

```xquery
math:tanh(0), round(math:tanh(1), 6)
```

sxml prints:

```text
0.0e0
7.61594e-1
```

### Large arguments approach 1 and -1

```xquery
math:tanh(100), math:tanh(-100)
```

sxml prints:

```text
1.0e0
-1.0e0
```

### Unlike sinh and cosh, it does not overflow

```xquery
math:tanh(1000)
```

sxml prints:

```text
1.0e0
```

## Conformance

- **W3C QT4 test suite** (`math-tanh`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

## See also

[math:sinh](/reference/math/sinh), [math:cosh](/reference/math/cosh), [math:tan](/reference/math/tan)
