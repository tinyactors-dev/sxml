---
title: fn:hours-from-duration
outline: [2, 3]
---

# fn:hours-from-duration

<span class="ref-badge ref-complete">Complete</span>

Returns the hours component of a duration, 0 to 23 (negative for a negative duration), after its seconds and minutes are carried up and whole days taken out.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of durations](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-hours-from-duration)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:hours-from-duration($value as xs:duration?) as xs:integer?
```

## When to use it

It is the hours part, not the total: `PT123H` gives 3, because 120 hours are 5 days. For the total length in hours, divide the duration by `xs:dayTimeDuration("PT1H")`.

## Examples

### A part, not a total

```xquery
hours-from-duration(xs:duration("PT123H")), xs:dayTimeDuration("PT123H") div xs:dayTimeDuration("PT1H")
```

sxml prints:

```text
3
123
```

### The parts of 5000 seconds

```xquery
let $d := xs:dayTimeDuration("PT5000S")
return (hours-from-duration($d), minutes-from-duration($d), seconds-from-duration($d))
```

sxml prints:

```text
1
23
20
```

### Negative durations

```xquery
hours-from-duration(xs:dayTimeDuration("-PT26H"))
```

sxml prints:

```text
-2
```

## Notes

- A `xs:yearMonthDuration` gives 0.

## Conformance

- **W3C QT4 test suite** (`fn-hours-from-duration`): 33 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:minutes-from-duration](/reference/fn/minutes-from-duration), [fn:days-from-duration](/reference/fn/days-from-duration), [fn:duration-to-seconds](/reference/fn/duration-to-seconds), [fn:hours-from-time](/reference/fn/hours-from-time)
