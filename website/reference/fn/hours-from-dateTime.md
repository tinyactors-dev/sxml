---
title: fn:hours-from-dateTime
outline: [2, 3]
---

# fn:hours-from-dateTime

<span class="ref-badge ref-complete">Complete</span>

Returns the hour of a date or time value, from 0 to 23, in the value's own timezone. In 4.0 it also reads an `xs:time`, and gives the empty sequence for a type without hours.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-hours-from-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:hours-from-dateTime(
  $value as (xs:dateTime | xs:date | xs:time | xs:gYear | xs:gYearMonth | xs:gMonth | xs:gMonthDay | xs:gDay)?
) as xs:integer?
```

## Examples

### The local hour, not the UTC hour

```xquery
hours-from-dateTime(xs:dateTime("2026-11-28T09:30:00-05:00"))
```

sxml prints:

```text
9
```

### 24:00:00 is hour 0 of the next day

```xquery
hours-from-dateTime(xs:dateTime("2026-11-28T24:00:00"))
```

sxml prints:

```text
0
```

### A date has no hours

```xquery
hours-from-dateTime(xs:date("2026-11-28")), hours-from-dateTime(xs:time("18:05:00"))
```

sxml prints:

```text
18
```

## Notes

- To read the hour in UTC, adjust first: `hours-from-dateTime(adjust-dateTime-to-timezone($t, xs:dayTimeDuration("PT0S")))`.

## Conformance

- **W3C QT4 test suite** (`fn-hours-from-dateTime`): 34 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:minutes-from-dateTime](/reference/fn/minutes-from-dateTime), [fn:seconds-from-dateTime](/reference/fn/seconds-from-dateTime), [fn:hours-from-time](/reference/fn/hours-from-time), [fn:adjust-dateTime-to-timezone](/reference/fn/adjust-dateTime-to-timezone)
