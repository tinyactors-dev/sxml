---
title: math:asin
outline: [2, 3]
---

# math:asin

<span class="ref-badge ref-complete">Complete</span>

Returns the arc sine of a number: the angle in radians, from -π/2 to π/2, whose sine it is.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-asin)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:asin($value as xs:double?) as xs:double?
```

## When to use it

Use it to recover an angle from a sine, as in the haversine formula for distances on a sphere. Multiply by `180 div math:pi()` for degrees.

## Examples

```xquery
math:asin(0), math:asin(1) eq math:pi() div 2
```

sxml prints:

```text
0.0e0
true()
```

### In degrees

```xquery
round(math:asin(0.5) * 180 div math:pi(), 6)
```

sxml prints:

```text
3.0e1
```

### Outside -1 to 1 there is no angle

```xquery
math:asin(-2)
```

sxml prints:

```text
NaN
```

## Notes

- An argument outside -1 to 1 gives NaN, not an error.

## Conformance

- **W3C QT4 test suite** (`math-asin`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 2 not run here

## See also

[math:sin](/reference/math/sin), [math:acos](/reference/math/acos), [math:atan](/reference/math/atan), [math:pi](/reference/math/pi)
