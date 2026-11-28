---
title: fn:seconds-from-dateTime
outline: [2, 3]
---

# fn:seconds-from-dateTime

<span class="ref-badge ref-complete">Complete</span>

Returns the seconds of a date or time value as an `xs:decimal`, fractional part included. In 4.0 it accepts every date and time type.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-seconds-from-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:seconds-from-dateTime(
  $value as (xs:dateTime | xs:date | xs:time | xs:gYear | xs:gYearMonth | xs:gMonth | xs:gMonthDay | xs:gDay)?
) as xs:decimal?
```

## When to use it

Unlike the year, month, day, hours and minutes functions it returns an `xs:decimal`, not an integer; take `floor()` of it for whole seconds.

## Examples

### Fractions of a second are kept

```xquery
seconds-from-dateTime(xs:dateTime("2026-11-28T09:30:07.250"))
```

sxml prints:

```text
7.25
```

```xquery
seconds-from-dateTime(xs:dateTime("2026-11-28T09:30:00")) instance of xs:decimal
```

sxml prints:

```text
true()
```

### A date has no seconds

```xquery
seconds-from-dateTime(xs:date("2026-11-28"))
```

sxml prints:

```text

```

## Conformance

- **W3C QT4 test suite** (`fn-seconds-from-dateTime`): 35 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:minutes-from-dateTime](/reference/fn/minutes-from-dateTime), [fn:seconds-from-time](/reference/fn/seconds-from-time), [fn:parts-of-dateTime](/reference/fn/parts-of-dateTime)
