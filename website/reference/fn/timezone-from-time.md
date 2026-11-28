---
title: fn:timezone-from-time
outline: [2, 3]
---

# fn:timezone-from-time

<span class="ref-badge ref-complete">Complete</span>

Returns the timezone of an `xs:time` as an `xs:dayTimeDuration` offset from UTC, or the empty sequence when it has none.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-timezone-from-time)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:timezone-from-time($value as xs:time?) as xs:dayTimeDuration?
```

## Examples

```xquery
timezone-from-time(xs:time("09:05:00+09:00"))
```

sxml prints:

```text
xs:dayTimeDuration("PT9H")
```

```xquery
timezone-from-time(xs:time("09:05:00"))
```

sxml prints:

```text

```

## Notes

- It accepts only an `xs:time`; `timezone-from-dateTime` accepts every date and time type in 4.0.

## Conformance

- **W3C QT4 test suite** (`fn-timezone-from-time`): 27 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:timezone-from-dateTime](/reference/fn/timezone-from-dateTime), [fn:timezone-from-date](/reference/fn/timezone-from-date), [fn:adjust-time-to-timezone](/reference/fn/adjust-time-to-timezone)
