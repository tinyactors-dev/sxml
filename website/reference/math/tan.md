---
title: math:tan
outline: [2, 3]
---

# math:tan

<span class="ref-badge ref-complete">Complete</span>

Returns the tangent of an angle given in radians.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-tan)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:tan($radians as xs:double?) as xs:double?
```

## When to use it

The angle is in radians: convert degrees with `$degrees * math:pi() div 180`. A slope given as an angle becomes a gradient: a 45-degree slope rises 1 for every 1 along.

## Examples

```xquery
math:tan(0), round(math:tan(math:pi() div 4), 10)
```

sxml prints:

```text
0.0e0
1.0e0
```

### No infinity at a right angle

```xquery
math:tan(math:pi() div 2) gt 1e16
```

sxml prints:

```text
true()
```

## Notes

- `math:pi() div 2` is not exactly a right angle as a double, so its tangent is a large finite number (about `1.6e16`), not infinity.

## Conformance

- **W3C QT4 test suite** (`math-tan`): 11 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 5 not run here

## See also

[math:atan](/reference/math/atan), [math:atan2](/reference/math/atan2), [math:sin](/reference/math/sin), [math:cos](/reference/math/cos), [math:tanh](/reference/math/tanh)
