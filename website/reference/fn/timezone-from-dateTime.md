---
title: fn:timezone-from-dateTime
outline: [2, 3]
---

# fn:timezone-from-dateTime

<span class="ref-badge ref-complete">Complete</span>

Returns the timezone written in a date or time value as an `xs:dayTimeDuration` offset from UTC, or the empty sequence when the value has none. In 4.0 it accepts every date and time type.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-timezone-from-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:timezone-from-dateTime(
  $value as (xs:dateTime | xs:date | xs:time | xs:gYear | xs:gYearMonth | xs:gMonth | xs:gMonthDay | xs:gDay)?
) as xs:dayTimeDuration?
```

## When to use it

Use it to tell whether a value carries a timezone at all: `empty(timezone-from-dateTime($t))` is true for a local time, which comparisons then read in the implicit timezone.

## Examples

```xquery
timezone-from-dateTime(xs:dateTime("2026-11-28T09:30:00-05:00"))
```

sxml prints:

```text
xs:dayTimeDuration("-PT5H")
```

### Z is a zero offset

```xquery
timezone-from-dateTime(xs:dateTime("2026-11-28T09:30:00Z"))
```

sxml prints:

```text
xs:dayTimeDuration("PT0S")
```

### No timezone, no result

```xquery
timezone-from-dateTime(xs:dateTime("2026-11-28T09:30:00"))
```

sxml prints:

```text

```

## Notes

- The result is an offset, not a named zone such as Europe/Berlin: the same zone has different offsets in summer and winter. `civil-timezone` looks up the offset of a named zone.

## Conformance

- **W3C QT4 test suite** (`fn-timezone-from-dateTime`): 41 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:adjust-dateTime-to-timezone](/reference/fn/adjust-dateTime-to-timezone), [fn:implicit-timezone](/reference/fn/implicit-timezone), [fn:civil-timezone](/reference/fn/civil-timezone), [fn:timezone-from-date](/reference/fn/timezone-from-date)
