---
title: fn:build-dateTime
outline: [2, 3]
---

# fn:build-dateTime

<span class="ref-badge ref-complete">Complete</span>

Builds a date, time or Gregorian value from a map of its parts (`year`, `month`, `day`, `hours`, `minutes`, `seconds`, `timezone`); which parts are present decides the type of the result.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Constructing a dateTime](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-build-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:build-dateTime($value as fn:dateTime-record?) as (xs:dateTime | xs:date | xs:time | xs:gYear | xs:gYearMonth | xs:gMonth | xs:gMonthDay | xs:gDay)?
```

## When to use it

The inverse of `parts-of-dateTime`: take a value apart, change one field with `map:put`, and build it again. It also saves assembling a lexical string from numbers with padding and separators.

## Examples

### The parts present decide the type

```xquery
build-dateTime({ "year": 2026, "month": 11, "day": 28 }),
build-dateTime({ "year": 2026 }),
build-dateTime({ "hours": 9, "minutes": 30, "seconds": 1.5 })
```

sxml prints:

```text
xs:date("2026-11-28")
xs:gYear("2026")
xs:time("09:30:01.5")
```

### The first day of the same month

```xquery
parts-of-dateTime(xs:date("2026-11-28"))
=> map:put("day", 1)
=> build-dateTime()
```

sxml prints:

```text
xs:date("2026-11-01")
```

### A day the month does not have

```xquery
build-dateTime({ "year": 2026, "month": 2, "day": 30 })
```

raises `err:FORG0001`.

### A year and a day make no type

```xquery
build-dateTime({ "year": 2026, "day": 3 })
```

raises `err:FODT0005`.

## Notes

- With all seven parts the result is an `xs:dateTimeStamp`. Parts not needed may be absent or the empty sequence; midnight is hours 0, not 24.

## Conformance

- **W3C QT4 test suite** (`fn-build-dateTime`): 91 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
- **Declared type:** parameter $value: the specification declares fn:dateTime-record?, sxml map(*)?

## See also

[fn:parts-of-dateTime](/reference/fn/parts-of-dateTime), [fn:dateTime](/reference/fn/dateTime), [fn:unix-dateTime](/reference/fn/unix-dateTime)
