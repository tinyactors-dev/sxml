---
title: fn:year-from-dateTime
outline: [2, 3]
---

# fn:year-from-dateTime

<span class="ref-badge ref-complete">Complete</span>

Returns the year of a date or time value as an `xs:integer`. In 4.0 it takes any of the date and time types, so it also reads the year of an `xs:date` or an `xs:gYearMonth`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-year-from-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:year-from-dateTime(
  $value as (xs:dateTime | xs:date | xs:time | xs:gYear | xs:gYearMonth | xs:gMonth | xs:gMonthDay | xs:gDay)?
) as xs:integer?
```

## When to use it

Use it to group or filter by year, such as `//order[year-from-dateTime(xs:dateTime(@placed)) = 2026]`. The year is read in the value's own timezone; adjust the value first to read it in another.

## Examples

```xquery
year-from-dateTime(xs:dateTime("2026-11-28T09:30:00-05:00"))
```

sxml prints:

```text
2026
```

### Any type that has a year

```xquery
year-from-dateTime(xs:date("2026-11-28")),
year-from-dateTime(xs:gYearMonth("1999-05"))
```

sxml prints:

```text
2026
1999
```

### A type without a year gives the empty sequence

```xquery
year-from-dateTime(xs:gMonth("--11"))
```

sxml prints:

```text

```

### A string must be cast first

```xquery
year-from-dateTime("2026-11-28T09:30:00")
```

raises `err:XPTY0004`.

## Notes

- Midnight written as `24:00:00` belongs to the next day: `year-from-dateTime(xs:dateTime("2026-12-31T24:00:00"))` is 2027.

## Conformance

- **W3C QT4 test suite** (`fn-year-from-dateTime`): 35 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:month-from-dateTime](/reference/fn/month-from-dateTime), [fn:day-from-dateTime](/reference/fn/day-from-dateTime), [fn:year-from-date](/reference/fn/year-from-date), [fn:parts-of-dateTime](/reference/fn/parts-of-dateTime)
