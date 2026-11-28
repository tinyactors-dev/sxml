---
title: math:pow
outline: [2, 3]
---

# math:pow

<span class="ref-badge ref-complete">Complete</span>

Raises a number to a power, which may be negative or fractional, and returns an `xs:double`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Trigonometric and exponential functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-math-pow)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/math`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
math:pow($x as xs:double?, $y as xs:numeric) as xs:double?
```

## When to use it

XPath has no power operator, so this is how you write x². The result is always a double, so round it before showing money, as in the compound interest example.

## Examples

```xquery
math:pow(2, 10), math:pow(10, -2), math:pow(-2, 3)
```

sxml prints:

```text
1.024e3
1.0e-2
-8.0e0
```

### Compound interest: 1000 at 5 % for 10 years

```xquery
round(1000 * math:pow(1.05, 10), 2)
```

sxml prints:

```text
1.62889e3
```

### A fractional power of a negative number has no real value

```xquery
math:pow(2, 0.5) eq math:sqrt(2), math:pow(-8, 1 div 3)
```

sxml prints:

```text
true()
NaN
```

### Zero to a negative power

```xquery
math:pow(0, -1)
```

sxml prints:

```text
INF
```

## Notes

- The exponent may be any numeric type, but the base becomes an `xs:double`, and so does the result: adaptive output shows `math:pow(2, 10)` as `1.024e3`, and large results lose digits: `xs:integer(math:pow(3, 40))` is 12157665459056928768, while 3 to the power 40 is 12157665459056928801.

## Conformance

- **W3C QT4 test suite** (`math-pow`): 34 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 35 passed, 0 failed, 0 not run here

## See also

[math:sqrt](/reference/math/sqrt), [math:exp](/reference/math/exp), [math:exp10](/reference/math/exp10), [math:log](/reference/math/log)
