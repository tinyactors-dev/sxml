---
title: fn:minutes-from-duration
outline: [2, 3]
---

# fn:minutes-from-duration

<span class="ref-badge ref-complete">Complete</span>

Returns the minutes component of a duration, 0 to 59 (negative for a negative duration), after whole hours are taken out.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of durations](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-minutes-from-duration)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:minutes-from-duration($value as xs:duration?) as xs:integer?
```

## When to use it

Use it to format a duration as hours and minutes. For the total in minutes, divide by `xs:dayTimeDuration("PT1M")`.

## Examples

### Minutes past the hour

```xquery
minutes-from-duration(xs:duration("PT90M")), hours-from-duration(xs:duration("PT90M"))
```

sxml prints:

```text
30
1
```

### A clock-style display

```xquery
let $d := xs:dayTimeDuration("PT2H5M")
return hours-from-duration($d) || ":" || format-integer(minutes-from-duration($d), "00")
```

sxml prints:

```text
"2:05"
```

### Negative durations

```xquery
minutes-from-duration(xs:duration("-PT5H6M"))
```

sxml prints:

```text
-6
```

## Conformance

- **W3C QT4 test suite** (`fn-minutes-from-duration`): 33 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:hours-from-duration](/reference/fn/hours-from-duration), [fn:seconds-from-duration](/reference/fn/seconds-from-duration), [fn:duration-to-seconds](/reference/fn/duration-to-seconds), [fn:minutes-from-time](/reference/fn/minutes-from-time)
