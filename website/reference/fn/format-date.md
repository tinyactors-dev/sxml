---
title: fn:format-date
outline: [2, 3]
---

# fn:format-date

<span class="ref-badge ref-complete">Complete</span>

Formats an `xs:date` as text from a picture string, with the same markers as `format-dateTime` for the year, month, day, weekday, week and day of the year.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Formatting dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-format-date)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:format-date(
  $value as xs:date?,
  $picture as xs:string,
  $language as xs:string? := (),
  $calendar as xs:string? := (),
  $place as xs:string? := ()
) as xs:string?
```

## When to use it

Use it for dates shown to people, from `"28/11/2026"` to `"twenty-eighth of November"`. A picture that names a time component, such as the hour, is an error for a date.

## Examples

### A numeric date

```xquery
format-date(xs:date("2026-11-28"), "[D01]/[M01]/[Y0001]")
```

sxml prints:

```text
"28/11/2026"
```

### A US-style long date

```xquery
format-date(xs:date("2026-11-28"), "[MNn] [D], [Y]")
```

sxml prints:

```text
"November 28, 2026"
```

### Words, ISO week and day of the year

```xquery
format-date(xs:date("2026-11-28"), "[Dwo] of [MNn]"),
format-date(xs:date("2026-11-28"), "[Y]-W[W01], day [d]")
```

sxml prints:

```text
"twenty-eighth of November"
"2026-W48, day 332"
```

### A date has no hours

```xquery
format-date(xs:date("2026-11-28"), "[H01]")
```

raises `err:FOFD1350`.

## Notes

- The first argument must be an `xs:date`: a string such as `"2026-11-28"` raises `XPTY0004`; cast it with `xs:date()` first. The empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-format-date`): 137 passed, 0 failed, 0 errors, 1 not run

## See also

[fn:format-dateTime](/reference/fn/format-dateTime), [fn:format-time](/reference/fn/format-time), [fn:format-integer](/reference/fn/format-integer)
