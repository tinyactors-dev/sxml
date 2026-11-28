---
title: math:atan
outline: [2, 3]
---

# math:atan

<span class="ref-badge ref-complete">Complete</span>

Returns the arc tangent of a number: the angle in radians, between -π/2 and π/2, whose tangent it is.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-atan)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:atan($value as xs:double?) as xs:double?
```

## When to use it

To get the angle of a point or a direction from its two coordinates, use `math:atan2($y, $x)`: `math:atan($y div $x)` loses the quadrant, and the division raises `FOAR0001` when `$x` is an integer or decimal 0.

## Examples

```xquery
math:atan(0), math:atan(1) eq math:pi() div 4
```

sxml prints:

```text
0.0e0
true()
```

### Infinity gives a right angle

```xquery
math:atan(xs:double("INF")) eq math:pi() div 2
```

sxml prints:

```text
true()
```

### atan cannot tell opposite directions apart

```xquery
math:atan(1 div 1) eq math:atan(-1 div -1), math:atan2(1, 1) eq math:atan2(-1, -1)
```

sxml prints:

```text
true()
false()
```

## Conformance

- **W3C QT4 test suite** (`math-atan`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 4 not run here

## See also

[math:atan2](/reference/math/atan2), [math:tan](/reference/math/tan), [math:asin](/reference/math/asin), [math:acos](/reference/math/acos)
