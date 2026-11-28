---
title: fn:timezone-from-date
outline: [2, 3]
---

# fn:timezone-from-date

<span class="ref-badge ref-complete">Complete</span>

Returns the timezone of an `xs:date` as an `xs:dayTimeDuration` offset from UTC, or the empty sequence for a date written without one.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-timezone-from-date)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:timezone-from-date($value as xs:date?) as xs:dayTimeDuration?
```

## Examples

```xquery
timezone-from-date(xs:date("2026-11-28+01:00"))
```

sxml prints:

```text
xs:dayTimeDuration("PT1H")
```

### Most dates have no timezone

```xquery
timezone-from-date(xs:date("2026-11-28"))
```

sxml prints:

```text

```

## Notes

- It accepts only an `xs:date`; `timezone-from-dateTime` accepts every date and time type in 4.0.

## Conformance

- **W3C QT4 test suite** (`fn-timezone-from-date`): 34 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:timezone-from-dateTime](/reference/fn/timezone-from-dateTime), [fn:timezone-from-time](/reference/fn/timezone-from-time), [fn:adjust-date-to-timezone](/reference/fn/adjust-date-to-timezone)
