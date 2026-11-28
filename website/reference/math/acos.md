---
title: math:acos
outline: [2, 3]
---

# math:acos

<span class="ref-badge ref-complete">Complete</span>

Returns the arc cosine of a number: the angle in radians, from 0 to π, whose cosine it is.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-acos)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:acos($value as xs:double?) as xs:double?
```

## When to use it

Use it to recover an angle from a cosine, such as the angle between two vectors from their dot product. Multiply by `180 div math:pi()` for degrees.

## Examples

```xquery
math:acos(1), math:acos(0) eq math:pi() div 2
```

sxml prints:

```text
0.0e0
true()
```

### In degrees

```xquery
round(math:acos(0.5) * 180 div math:pi(), 6)
```

sxml prints:

```text
6.0e1
```

### Outside -1 to 1 there is no angle

```xquery
math:acos(2)
```

sxml prints:

```text
NaN
```

## Notes

- An argument outside -1 to 1 gives NaN, not an error; the empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`math-acos`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 3 not run here

## See also

[math:cos](/reference/math/cos), [math:asin](/reference/math/asin), [math:atan](/reference/math/atan), [math:pi](/reference/math/pi)
