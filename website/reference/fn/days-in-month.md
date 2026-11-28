---
title: fn:days-in-month
outline: [2, 3]
---

# fn:days-in-month

<span class="ref-badge ref-complete">Complete</span>

Returns how many days the month of a date, dateTime or year-month has: 28, 29, 30 or 31, with February's leap years counted.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-days-in-month)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:days-in-month($value as (xs:dateTime | xs:date | xs:gYearMonth)?) as xs:integer?
```

## When to use it

Use it for month-end arithmetic and for leap-year tests, instead of a hand-written table of month lengths.

## Examples

### February in a leap year and in a common year

```xquery
days-in-month(xs:date("2028-02-10")), days-in-month(xs:date("2026-02-10"))
```

sxml prints:

```text
29
28
```

### A year and a month are enough

```xquery
days-in-month(xs:gYearMonth("2026-04"))
```

sxml prints:

```text
30
```

### A month without a year has no length

```xquery
days-in-month(xs:gMonth("--02"))
```

raises `err:XPTY0004`.

## Notes

- The empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-days-in-month`): 18 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:day-from-date](/reference/fn/day-from-date), [fn:month-from-date](/reference/fn/month-from-date), [fn:build-dateTime](/reference/fn/build-dateTime)
