---
title: math:log
outline: [2, 3]
---

# math:log

<span class="ref-badge ref-complete">Complete</span>

Returns the natural logarithm (base e) of a number.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-log)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:log($value as xs:double?) as xs:double?
```

## When to use it

Use it for growth rates, log scales and logarithms to any base: `math:log($x) div math:log(2)` is the base-2 logarithm. For base 10 use `math:log10`.

## Examples

```xquery
math:log(1), math:log(math:e())
```

sxml prints:

```text
0.0e0
1.0e0
```

### A logarithm to base 2: the bits needed for 1000 values

```xquery
ceiling(math:log(1000) div math:log(2))
```

sxml prints:

```text
1.0e1
```

### Zero and negative numbers

```xquery
math:log(0), math:log(-1)
```

sxml prints:

```text
-INF
NaN
```

## Notes

- Zero gives negative infinity and a negative number NaN; neither is an error, so check the input when it may not be positive.

## Conformance

- **W3C QT4 test suite** (`math-log`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here

## See also

[math:log10](/reference/math/log10), [math:exp](/reference/math/exp), [math:pow](/reference/math/pow), [math:e](/reference/math/e)
