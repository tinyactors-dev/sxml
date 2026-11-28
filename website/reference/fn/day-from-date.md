---
title: fn:day-from-date
outline: [2, 3]
---

# fn:day-from-date

<span class="ref-badge ref-complete">Complete</span>

Returns the day of the month of an `xs:date`, from 1 to 31.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-day-from-date)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:day-from-date($value as xs:date?) as xs:integer?
```

## Examples

```xquery
day-from-date(xs:date("2026-11-28"))
```

sxml prints:

```text
28
```

### The last day of the same month

```xquery
let $d := xs:date("2026-11-28")
return $d + xs:dayTimeDuration("P1D") * (days-in-month($d) - day-from-date($d))
```

sxml prints:

```text
xs:date("2026-11-30")
```

## Notes

- It accepts only an `xs:date`; for an `xs:dateTime` use `day-from-dateTime`. The empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-day-from-date`): 27 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:month-from-date](/reference/fn/month-from-date), [fn:year-from-date](/reference/fn/year-from-date), [fn:day-from-dateTime](/reference/fn/day-from-dateTime), [fn:days-in-month](/reference/fn/days-in-month)
