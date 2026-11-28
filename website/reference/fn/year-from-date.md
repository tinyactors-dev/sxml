---
title: fn:year-from-date
outline: [2, 3]
---

# fn:year-from-date

<span class="ref-badge ref-complete">Complete</span>

Returns the year of an `xs:date` as an integer: year `0000` is 1 BCE, and earlier years are negative.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-year-from-date)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:year-from-date($value as xs:date?) as xs:integer?
```

## When to use it

It takes an `xs:date` only. `year-from-dateTime` reads the year of any date or time type in 4.0, including dates, so it is the one to use when the input type varies.

## Examples

```xquery
year-from-date(xs:date("2026-11-28+01:00"))
```

sxml prints:

```text
2026
```

### Years before 1 CE

```xquery
year-from-date(xs:date("-0044-03-15"))
```

sxml prints:

```text
-44
```

### An xs:dateTime is not an xs:date

```xquery
year-from-date(xs:dateTime("2026-11-28T09:30:00"))
```

raises `err:XPTY0004`.

## Notes

- The empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-year-from-date`): 29 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:month-from-date](/reference/fn/month-from-date), [fn:day-from-date](/reference/fn/day-from-date), [fn:year-from-dateTime](/reference/fn/year-from-dateTime)
