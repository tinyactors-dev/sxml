---
title: fn:round
outline: [2, 3]
---

# fn:round

<span class="ref-badge ref-complete">Complete</span>

Rounds a number to a given number of decimal places (whole numbers by default, tens or hundreds with a negative precision), with halves rounded up unless a rounding mode says otherwise.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on numeric values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-round)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:round(
  $value as xs:numeric?,
  $precision as xs:integer? := 0,
  $mode as enum('floor', 'ceiling', 'toward-zero', 'away-from-zero', 'half-to-floor', 'half-to-ceiling', 'half-toward-zero', 'half-away-from-zero', 'half-to-even')? := 'half-to-ceiling'
) as xs:numeric?
```

## When to use it

The default mode, `"half-to-ceiling"`, rounds 2.5 to 3 and -2.5 to -2. Pass a third argument for other conventions: `"half-to-even"` (banker's rounding, the same as `round-half-to-even`), `"half-away-from-zero"` (the school rule), or `"floor"`, `"ceiling"`, `"toward-zero"` and `"away-from-zero"` to round every value in one direction, not only halves.

For money, keep amounts in `xs:decimal`: then 1.005 rounds to 1.01. The double 1.005e0 is really 1.00499..., so it rounds to 1.

## Examples

### Halves go up, toward positive infinity

```xquery
round(2.5), round(-2.5), round(2.4)
```

sxml prints:

```text
3
-2
2
```

### Decimal places and powers of ten

```xquery
round(3.14159, 2), round(8452, -2)
```

sxml prints:

```text
3.14
8500
```

### Rounding modes

```xquery
round(-2.5, 0, "half-away-from-zero"), round(2.5, 0, "half-to-even"), round(2.567, 1, "floor")
```

sxml prints:

```text
-3
2
2.5
```

### Doubles round their exact binary value

```xquery
round(1.005, 2), round(1.005e0, 2)
```

sxml prints:

```text
1.01
1.0e0
```

```xquery
round(2.5, 0, "up")
```

raises `err:XPTY0004`.

## Notes

- The result keeps the argument's type: `round(2.4)` is the `xs:decimal` 2, and a double stays a double.

## Conformance

- **W3C QT4 test suite** (`fn-round`): 380 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 21 passed, 0 failed, 4 not run here
- **Declared type:** parameter $mode: the specification declares enum('floor', 'ceiling', 'toward-zero', 'away-from-zero', 'half-to-floor', 'half-to-ceiling', 'half-toward-zero', 'half-away-from-zero', 'half-to-even')?, sxml xs:string?

## See also

[fn:round-half-to-even](/reference/fn/round-half-to-even), [fn:floor](/reference/fn/floor), [fn:ceiling](/reference/fn/ceiling), [fn:format-number](/reference/fn/format-number), [fn:divide-decimals](/reference/fn/divide-decimals)
