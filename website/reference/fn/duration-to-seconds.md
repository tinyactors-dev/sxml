---
title: fn:duration-to-seconds
outline: [2, 3]
---

# fn:duration-to-seconds

<span class="ref-badge ref-complete">Complete</span>

Returns the whole length of an `xs:dayTimeDuration` in seconds, as an `xs:decimal`, fractions and sign included.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Constructing durations](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-duration-to-seconds)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:duration-to-seconds($value as xs:dayTimeDuration?) as xs:decimal?
```

## When to use it

Use it to turn the difference of two times into a number for arithmetic, comparison with a threshold, or output to a system that counts seconds. `seconds-from-duration` gives only the seconds part.

## Examples

### The total, not a part

```xquery
duration-to-seconds(xs:dayTimeDuration("PT1H30M")), duration-to-seconds(xs:dayTimeDuration("-P1DT0.5S"))
```

sxml prints:

```text
5400
-86400.5
```

### Elapsed time between two timestamps

```xquery
duration-to-seconds(xs:dateTime("2026-11-28T18:00:00") - xs:dateTime("2026-11-28T17:59:00.25"))
```

sxml prints:

```text
59.75
```

### Years and months have no length in seconds

```xquery
duration-to-seconds(xs:duration("P1Y"))
```

raises `err:XPTY0004`.

## Notes

- An `xs:duration` with only days and times, such as `xs:duration("PT5S")`, is accepted: it is converted to `xs:dayTimeDuration`. One with years or months is a type error.

## Conformance

- **W3C QT4 test suite** (`fn-duration-to-seconds`): 18 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:seconds](/reference/fn/seconds), [fn:seconds-from-duration](/reference/fn/seconds-from-duration), [fn:days-from-duration](/reference/fn/days-from-duration)
