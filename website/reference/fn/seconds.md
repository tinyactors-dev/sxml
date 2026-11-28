---
title: fn:seconds
outline: [2, 3]
---

# fn:seconds

<span class="ref-badge ref-complete">Complete</span>

Turns a number of seconds, fractions allowed, into an `xs:dayTimeDuration`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Constructing durations](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-seconds)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:seconds($value as xs:decimal?) as xs:dayTimeDuration?
```

## When to use it

Use it to do arithmetic on dates and times with numbers you have in seconds: timeouts, durations from a log, Unix timestamps. Add the result to an `xs:dateTime`, or multiply it. `duration-to-seconds` goes the other way.

## Examples

### Seconds as a duration

```xquery
seconds(90), seconds(0.001), seconds(86400)
```

sxml prints:

```text
xs:dayTimeDuration("PT1M30S")
xs:dayTimeDuration("PT0.001S")
xs:dayTimeDuration("P1D")
```

### A Unix timestamp as a date and time

```xquery
xs:dateTime("1970-01-01T00:00:00Z") + seconds(1764288000)
```

sxml prints:

```text
xs:dateTime("2025-11-28T00:00:00Z")
```

### A deadline

```xquery
xs:dateTime("2026-11-28T09:00:00") + seconds(45 * 60)
```

sxml prints:

```text
xs:dateTime("2026-11-28T09:45:00")
```

### NaN is not a number of seconds

```xquery
seconds(number("NaN"))
```

raises `err:FOCA0002`.

## Notes

- A negative number gives a negative duration, `seconds(-1.5)` is `-PT1.5S`, and `()` gives `()`.

## Conformance

- **W3C QT4 test suite** (`fn-seconds`): 24 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:duration-to-seconds](/reference/fn/duration-to-seconds), [fn:seconds-from-duration](/reference/fn/seconds-from-duration), [fn:current-dateTime](/reference/fn/current-dateTime)
