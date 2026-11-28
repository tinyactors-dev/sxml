---
title: math:sin
outline: [2, 3]
---

# math:sin

<span class="ref-badge ref-complete">Complete</span>

Returns the sine of an angle given in radians.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-sin)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:sin($radians as xs:double?) as xs:double?
```

## When to use it

The angle is in radians: convert degrees with `$degrees * math:pi() div 180`. With `math:cos` it places points on a circle, as in a pie chart: `$cy + $r * math:sin($angle)`.

## Examples

```xquery
math:sin(0), math:sin(math:pi() div 2)
```

sxml prints:

```text
0.0e0
1.0e0
```

### 30 degrees, rounded to hide the double's error

```xquery
math:sin(30 * math:pi() div 180), round(math:sin(30 * math:pi() div 180), 10)
```

sxml prints:

```text
4.9999999999999994e-1
5.0e-1
```

## Notes

- Infinity and NaN give NaN; the empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`math-sin`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 3 not run here

## See also

[math:cos](/reference/math/cos), [math:tan](/reference/math/tan), [math:asin](/reference/math/asin), [math:pi](/reference/math/pi), [math:sinh](/reference/math/sinh)
