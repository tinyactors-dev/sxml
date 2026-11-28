---
title: math:exp
outline: [2, 3]
---

# math:exp

<span class="ref-badge ref-complete">Complete</span>

Returns e raised to the given power, the inverse of `math:log`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-exp)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:exp($value as xs:double?) as xs:double?
```

## When to use it

Use it for continuous growth and decay, as in `$amount * math:exp($rate * $years)`, and to undo a natural logarithm. For powers of 10 use `math:exp10`, for other bases `math:pow`.

## Examples

```xquery
math:exp(0), math:exp(1) eq math:e()
```

sxml prints:

```text
1.0e0
true()
```

### Continuous compounding: 1000 at 5 % for 10 years

```xquery
round(1000 * math:exp(0.05 * 10), 2)
```

sxml prints:

```text
1.64872e3
```

### Large and very negative powers

```xquery
math:exp(1000), math:exp(-1000)
```

sxml prints:

```text
INF
0.0e0
```

## Conformance

- **W3C QT4 test suite** (`math-exp`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 1 not run here

## See also

[math:log](/reference/math/log), [math:exp10](/reference/math/exp10), [math:pow](/reference/math/pow), [math:e](/reference/math/e)
