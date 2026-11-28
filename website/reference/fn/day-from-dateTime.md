---
title: fn:day-from-dateTime
outline: [2, 3]
---

# fn:day-from-dateTime

<span class="ref-badge ref-complete">Complete</span>

Returns the day of the month of a date or time value, from 1 to 31, as it reads in the value's own timezone. In 4.0 it accepts every date and time type.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-day-from-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:day-from-dateTime(
  $value as (xs:dateTime | xs:date | xs:time | xs:gYear | xs:gYearMonth | xs:gMonth | xs:gMonthDay | xs:gDay)?
) as xs:integer?
```

## When to use it

The day depends on the timezone the value is written in. To compare days across timezones, bring the values to one timezone first with `adjust-dateTime-to-timezone`.

## Examples

```xquery
day-from-dateTime(xs:dateTime("2026-11-28T09:30:00"))
```

sxml prints:

```text
28
```

### The same instant is the next day in UTC

```xquery
let $t := xs:dateTime("2026-11-28T23:30:00-05:00")
return (day-from-dateTime($t),
        day-from-dateTime(adjust-dateTime-to-timezone($t, xs:dayTimeDuration("PT0S"))))
```

sxml prints:

```text
28
29
```

### A type without a day

```xquery
day-from-dateTime(xs:gYearMonth("2026-11"))
```

sxml prints:

```text

```

## Conformance

- **W3C QT4 test suite** (`fn-day-from-dateTime`): 34 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:month-from-dateTime](/reference/fn/month-from-dateTime), [fn:year-from-dateTime](/reference/fn/year-from-dateTime), [fn:day-from-date](/reference/fn/day-from-date), [fn:days-in-month](/reference/fn/days-in-month)
