---
title: fn:months-from-duration
outline: [2, 3]
---

# fn:months-from-duration

<span class="ref-badge ref-complete">Complete</span>

Returns the months component, 0 to 11 (or 0 to -11 for a negative duration), left after whole years are taken out of a duration's months.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of durations](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-months-from-duration)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:months-from-duration($value as xs:duration?) as xs:integer?
```

## When to use it

Use it with `years-from-duration` to show "1 year 2 months". For the total number of months, divide by `xs:yearMonthDuration("P1M")`.

## Examples

### What remains after the years

```xquery
months-from-duration(xs:yearMonthDuration("P14M")), years-from-duration(xs:yearMonthDuration("P14M"))
```

sxml prints:

```text
2
1
```

### The total number of months

```xquery
xs:yearMonthDuration("P1Y2M") div xs:yearMonthDuration("P1M")
```

sxml prints:

```text
14
```

### Negative durations give negative parts

```xquery
months-from-duration(xs:duration("-P15M"))
```

sxml prints:

```text
-3
```

## Notes

- A `xs:dayTimeDuration` has no months: `months-from-duration(xs:dayTimeDuration("P60D"))` is 0.

## Conformance

- **W3C QT4 test suite** (`fn-months-from-duration`): 33 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:years-from-duration](/reference/fn/years-from-duration), [fn:days-from-duration](/reference/fn/days-from-duration), [fn:month-from-date](/reference/fn/month-from-date)
