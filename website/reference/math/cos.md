---
title: math:cos
outline: [2, 3]
---

# math:cos

<span class="ref-badge ref-complete">Complete</span>

Returns the cosine of an angle given in radians.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-cos)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:cos($radians as xs:double?) as xs:double?
```

## When to use it

The angle is in radians: convert degrees with `$degrees * math:pi() div 180`. Use it with `math:sin` to place points on a circle, as in an SVG chart: `$cx + $r * math:cos($angle)`.

## Examples

```xquery
math:cos(0), math:cos(math:pi())
```

sxml prints:

```text
1.0e0
-1.0e0
```

### 60 degrees, rounded to hide the double's error

```xquery
round(math:cos(60 * math:pi() div 180), 10)
```

sxml prints:

```text
5.0e-1
```

### Not exactly zero at a right angle

```xquery
math:cos(math:pi() div 2) ne 0, round(math:cos(math:pi() div 2), 10)
```

sxml prints:

```text
true()
0.0e0
```

## Notes

- Infinity and NaN give NaN; the empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`math-cos`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 3 not run here

## See also

[math:sin](/reference/math/sin), [math:tan](/reference/math/tan), [math:acos](/reference/math/acos), [math:pi](/reference/math/pi), [math:cosh](/reference/math/cosh)
