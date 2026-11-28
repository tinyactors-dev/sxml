---
title: fn:seconds-from-time
outline: [2, 3]
---

# fn:seconds-from-time

<span class="ref-badge ref-complete">Complete</span>

Returns the seconds of an `xs:time` as an `xs:decimal`, keeping the fraction of a second.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-seconds-from-time)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:seconds-from-time($value as xs:time?) as xs:decimal?
```

## Examples

```xquery
seconds-from-time(xs:time("09:05:30.125"))
```

sxml prints:

```text
30.125
```

### Whole seconds

```xquery
floor(seconds-from-time(xs:time("09:05:30.125")))
```

sxml prints:

```text
30
```

## Notes

- It accepts only an `xs:time`; for an `xs:dateTime` use `seconds-from-dateTime`.

## Conformance

- **W3C QT4 test suite** (`fn-seconds-from-time`): 28 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:minutes-from-time](/reference/fn/minutes-from-time), [fn:hours-from-time](/reference/fn/hours-from-time), [fn:seconds-from-dateTime](/reference/fn/seconds-from-dateTime)
