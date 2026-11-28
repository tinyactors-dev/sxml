---
title: fn:seconds-from-duration
outline: [2, 3]
---

# fn:seconds-from-duration

<span class="ref-badge ref-complete">Complete</span>

Returns the seconds component of a duration as an `xs:decimal`, fractions included, after whole minutes are taken out: under 60, and negative for a negative duration.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of durations](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-seconds-from-duration)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:seconds-from-duration($value as xs:duration?) as xs:decimal?
```

## When to use it

It is the seconds part only. For the length of a whole `xs:dayTimeDuration` in seconds, use `duration-to-seconds`.

## Examples

### Fractions are kept

```xquery
seconds-from-duration(xs:duration("PT1M30.5S"))
```

sxml prints:

```text
30.5
```

### Part versus total

```xquery
seconds-from-duration(xs:dayTimeDuration("-PT256S")), duration-to-seconds(xs:dayTimeDuration("-PT256S"))
```

sxml prints:

```text
-16
-256
```

## Notes

- A `xs:yearMonthDuration` gives 0.

## Conformance

- **W3C QT4 test suite** (`fn-seconds-from-duration`): 33 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:duration-to-seconds](/reference/fn/duration-to-seconds), [fn:minutes-from-duration](/reference/fn/minutes-from-duration), [fn:seconds](/reference/fn/seconds), [fn:seconds-from-time](/reference/fn/seconds-from-time)
