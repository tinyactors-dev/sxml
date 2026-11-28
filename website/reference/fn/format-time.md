---
title: fn:format-time
outline: [2, 3]
---

# fn:format-time

<span class="ref-badge ref-complete">Complete</span>

Formats an `xs:time` as text from a picture string, with the same markers as `format-dateTime` for hours, minutes, seconds, fractions of a second, AM/PM and the timezone.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Formatting dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-format-time)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:format-time(
  $value as xs:time?,
  $picture as xs:string,
  $language as xs:string? := (),
  $calendar as xs:string? := (),
  $place as xs:string? := ()
) as xs:string?
```

## Examples

### A 12-hour clock

```xquery
format-time(xs:time("15:05:00"), "[h1]:[m01] [Pn]")
```

sxml prints:

```text
"3:05 pm"
```

### Fractions of a second and the timezone

```xquery
format-time(xs:time("15:05:00.5+02:00"), "[H01]:[m01]:[s01].[f1] [Z0000]")
```

sxml prints:

```text
"15:05:00.5 +0200"
```

### Midnight on a 12-hour clock is 12 am

```xquery
format-time(xs:time("00:05:00"), "[h]:[m01] [P]")
```

sxml prints:

```text
"12:05 am"
```

### A time has no day

```xquery
format-time(xs:time("15:05:00"), "[D]")
```

raises `err:FOFD1350`.

## Notes

- `[m]` is minutes and `[M]` the month: `[M]` in a time picture raises `FOFD1350`.

## Conformance

- **W3C QT4 test suite** (`fn-format-time`): 97 passed, 0 failed, 0 errors, 1 not run

## See also

[fn:format-dateTime](/reference/fn/format-dateTime), [fn:format-date](/reference/fn/format-date), [fn:hours-from-time](/reference/fn/hours-from-time)
