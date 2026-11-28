---
title: fn:minutes-from-dateTime
outline: [2, 3]
---

# fn:minutes-from-dateTime

<span class="ref-badge ref-complete">Complete</span>

Returns the minutes of a date or time value, from 0 to 59, as written in the value's own timezone. In 4.0 it accepts every date and time type.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-minutes-from-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:minutes-from-dateTime(
  $value as (xs:dateTime | xs:date | xs:time | xs:gYear | xs:gYearMonth | xs:gMonth | xs:gMonthDay | xs:gDay)?
) as xs:integer?
```

## Examples

```xquery
minutes-from-dateTime(xs:dateTime("2026-11-28T09:45:10"))
```

sxml prints:

```text
45
```

### A half-hour timezone moves the minutes

```xquery
let $t := xs:dateTime("2026-11-28T09:00:00+05:30")
return (minutes-from-dateTime($t),
        minutes-from-dateTime(adjust-dateTime-to-timezone($t, xs:dayTimeDuration("PT0S"))))
```

sxml prints:

```text
0
30
```

### A date has no minutes

```xquery
minutes-from-dateTime(xs:date("2026-11-28"))
```

sxml prints:

```text

```

## Conformance

- **W3C QT4 test suite** (`fn-minutes-from-dateTime`): 34 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:hours-from-dateTime](/reference/fn/hours-from-dateTime), [fn:seconds-from-dateTime](/reference/fn/seconds-from-dateTime), [fn:minutes-from-time](/reference/fn/minutes-from-time)
