---
title: fn:days-from-duration
outline: [2, 3]
---

# fn:days-from-duration

<span class="ref-badge ref-complete">Complete</span>

Returns the days component of a duration, with hours, minutes and seconds carried into days first, so `P3DT55H` gives 5.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of durations](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-days-from-duration)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:days-from-duration($value as xs:duration?) as xs:integer?
```

## When to use it

Use it to show the difference of two dates or times in parts, with `hours-from-duration` and the others. The days are not converted to months or years, so for a difference of dates it is the whole number of days.

## Examples

### Hours carry into days

```xquery
days-from-duration(xs:duration("P3DT55H")), hours-from-duration(xs:duration("P3DT55H"))
```

sxml prints:

```text
5
7
```

### The parts of an elapsed time

```xquery
let $elapsed := xs:dateTime("2026-11-28T18:00:00") - xs:dateTime("2026-11-27T09:30:00")
return (days-from-duration($elapsed), hours-from-duration($elapsed), minutes-from-duration($elapsed))
```

sxml prints:

```text
1
8
30
```

### Days between two dates

```xquery
days-from-duration(xs:date("2027-01-01") - xs:date("2026-11-28"))
```

sxml prints:

```text
34
```

## Notes

- Years and months are never turned into days: `days-from-duration(xs:duration("P1Y"))` is 0.

## Conformance

- **W3C QT4 test suite** (`fn-days-from-duration`): 33 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:hours-from-duration](/reference/fn/hours-from-duration), [fn:months-from-duration](/reference/fn/months-from-duration), [fn:duration-to-seconds](/reference/fn/duration-to-seconds), [fn:day-from-date](/reference/fn/day-from-date)
