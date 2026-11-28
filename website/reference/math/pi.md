---
title: math:pi
outline: [2, 3]
---

# math:pi

<span class="ref-badge ref-complete">Complete</span>

Returns π, the ratio of a circle's circumference to its diameter, as the closest `xs:double`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-pi)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:pi() as xs:double
```

## When to use it

Use it for circles and for converting between degrees and radians: the trigonometric functions take radians, so `30 * math:pi() div 180` is 30 degrees.

## Examples

```xquery
math:pi()
```

sxml prints:

```text
3.141592653589793e0
```

### Degrees to radians

```xquery
round(math:sin(30 * math:pi() div 180), 10)
```

sxml prints:

```text
5.0e-1
```

### The area of a circle of radius 2, to two places

```xquery
round(math:pi() * math:pow(2, 2), 2)
```

sxml prints:

```text
1.257e1
```

## Notes

- The value is a double, so results built from it carry rounding errors: `math:sin(math:pi())` is about `1.2e-16`, not 0. Round before comparing or printing.

## Conformance

- **W3C QT4 test suite** (`math-pi`): 5 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

## See also

[math:e](/reference/math/e), [math:sin](/reference/math/sin), [math:cos](/reference/math/cos), [math:atan2](/reference/math/atan2)
