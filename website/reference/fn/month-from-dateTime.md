---
title: fn:month-from-dateTime
outline: [2, 3]
---

# fn:month-from-dateTime

<span class="ref-badge ref-complete">Complete</span>

Returns the month of a date or time value as an integer from 1 to 12. In 4.0 it accepts every date and time type, and gives the empty sequence for one without a month.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-month-from-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:month-from-dateTime(
  $value as (xs:dateTime | xs:date | xs:time | xs:gYear | xs:gYearMonth | xs:gMonth | xs:gMonthDay | xs:gDay)?
) as xs:integer?
```

## Examples

```xquery
month-from-dateTime(xs:dateTime("2026-11-28T09:30:00"))
```

sxml prints:

```text
11
```

### Gregorian types work too

```xquery
month-from-dateTime(xs:gMonthDay("--02-29"))
```

sxml prints:

```text
2
```

### Counting orders per month

With this document as the context item:

```xml
<orders><order placed="2026-01-05T10:00:00"/><order placed="2026-01-20T16:00:00"/><order placed="2026-02-02T08:00:00"/></orders>
```

```xquery
for $m in 1 to 2
return count(//order[month-from-dateTime(xs:dateTime(@placed)) = $m])
```

sxml prints:

```text
2
1
```

## Notes

- The month is read in the value's own timezone. To get a month name rather than a number, use `format-dateTime($value, "[MNn]")`.

## Conformance

- **W3C QT4 test suite** (`fn-month-from-dateTime`): 34 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:year-from-dateTime](/reference/fn/year-from-dateTime), [fn:day-from-dateTime](/reference/fn/day-from-dateTime), [fn:month-from-date](/reference/fn/month-from-date), [fn:format-dateTime](/reference/fn/format-dateTime)
