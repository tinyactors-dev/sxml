---
title: fn:years-from-duration
outline: [2, 3]
---

# fn:years-from-duration

<span class="ref-badge ref-complete">Complete</span>

Returns the years component of a duration after its months are carried into years, so `P20Y15M` gives 21; negative for a negative duration.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of durations](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-years-from-duration)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:years-from-duration($value as xs:duration?) as xs:integer?
```

## When to use it

Use it to show a duration in parts, together with `months-from-duration`. It is not a total: for the length of a `xs:yearMonthDuration` in months, divide it by `xs:yearMonthDuration("P1M")`.

## Examples

### Months carry into years

```xquery
years-from-duration(xs:duration("P20Y15M")), months-from-duration(xs:duration("P20Y15M"))
```

sxml prints:

```text
21
3
```

### The sign of the duration

```xquery
years-from-duration(xs:yearMonthDuration("-P15M"))
```

sxml prints:

```text
-1
```

### Days never become years

```xquery
years-from-duration(xs:dayTimeDuration("P400D"))
```

sxml prints:

```text
0
```

## Notes

- A year has no fixed number of days, so the day and time part of a duration never contributes, however large.
- The argument must be a duration; a string such as `"P1Y"` is a type error, so write `xs:duration("P1Y")`.

## Conformance

- **W3C QT4 test suite** (`fn-years-from-duration`): 33 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:months-from-duration](/reference/fn/months-from-duration), [fn:days-from-duration](/reference/fn/days-from-duration), [fn:year-from-date](/reference/fn/year-from-date)
