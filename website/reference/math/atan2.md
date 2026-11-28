---
title: math:atan2
outline: [2, 3]
---

# math:atan2

<span class="ref-badge ref-complete">Complete</span>

Returns the angle in radians, from -π to π, between the positive x-axis and the point (`$x`, `$y`). Note the order: `$y` comes first.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-atan2)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:atan2($y as xs:double, $x as xs:double) as xs:double
```

## When to use it

Use it for the direction of a vector or a bearing between two points: unlike `math:atan($y div $x)`, it knows the quadrant from the signs of both coordinates and works when `$x` is 0.

## Examples

### The four quadrants

```xquery
(math:atan2(1, 1), math:atan2(1, -1), math:atan2(-1, -1), math:atan2(-1, 1)) ! round(. * 180 div math:pi())
```

sxml prints:

```text
4.5e1
1.35e2
-1.35e2
-4.5e1
```

### Straight up, where atan would divide by zero

```xquery
math:atan2(3, 0) eq math:pi() div 2
```

sxml prints:

```text
true()
```

### Both arguments are required

```xquery
math:atan2((), 1)
```

raises `err:XPTY0004`.

## Notes

- Neither argument may be the empty sequence, so a missing coordinate is an error, not an empty result. The sign of a zero `$y` matters: `math:atan2(0e0, -1)` is π and `math:atan2(-0e0, -1)` is -π.

## Conformance

- **W3C QT4 test suite** (`math-atan2`): 10 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here

## See also

[math:atan](/reference/math/atan), [math:pi](/reference/math/pi), [math:sqrt](/reference/math/sqrt)
