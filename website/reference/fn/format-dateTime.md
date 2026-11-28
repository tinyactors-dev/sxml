---
title: fn:format-dateTime
outline: [2, 3]
---

# fn:format-dateTime

<span class="ref-badge ref-complete">Complete</span>

Formats an `xs:dateTime` as text from a picture string such as `"[D] [MNn] [Y]"`: each bracketed marker names a component and how to write it (digits, words, names, ordinals), and the text between them is copied.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Formatting dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-format-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:format-dateTime(
  $value as xs:dateTime?,
  $picture as xs:string,
  $language as xs:string? := (),
  $calendar as xs:string? := (),
  $place as xs:string? := ()
) as xs:string?
```

## When to use it

Use it whenever a date must be shown to people: the picture says what a format string says in other languages, with names of months and days in the language you ask for. For the plain ISO form, `string($t)` is enough.

## Examples

### Fixed-width digits

```xquery
format-dateTime(xs:dateTime("2026-11-28T09:05:07"), "[Y0001]-[M01]-[D01] [H01]:[m01]")
```

sxml prints:

```text
"2026-11-28 09:05"
```

### Names and ordinals

```xquery
format-dateTime(xs:dateTime("2026-11-28T15:05:00"), "[FNn], [D1o] [MNn] [Y] at [h1]:[m01] [PN]")
```

sxml prints:

```text
"Saturday, 28th November 2026 at 3:05 PM"
```

### In another language

```xquery
format-dateTime(xs:dateTime("2026-03-28T09:05:00"), "[FNn], [D]. [MNn] [Y]", "de")
```

sxml prints:

```text
"Samstag, 28. März 2026"
```

### A picture with an unknown component

```xquery
format-dateTime(xs:dateTime("2026-11-28T09:05:07"), "[Q]")
```

raises `err:FOFD1340`.

## Notes

- The letters are case-sensitive: `[M]` is the month and `[m]` the minute, `[H]` the hour of a 24-hour clock and `[h]` of a 12-hour clock. `[MNn,3-3]` abbreviates the month name to three letters; `[Y01]` gives a two-digit year.
- A literal bracket is written twice: `"[[[Y]]]"` gives `"[2026]"`. For a language it has no names for, sxml falls back to English and marks the result with a `[Language: en]` prefix.

## Conformance

- **W3C QT4 test suite** (`fn-format-dateTime`): 93 passed, 0 failed, 0 errors, 1 not run

## See also

[fn:format-date](/reference/fn/format-date), [fn:format-time](/reference/fn/format-time), [fn:format-integer](/reference/fn/format-integer), [fn:parse-ietf-date](/reference/fn/parse-ietf-date)
