---
title: fn:adjust-time-to-timezone
outline: [2, 3]
---

# fn:adjust-time-to-timezone

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Adjusts an `xs:time` value to a specific timezone, or to no timezone at all.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-adjust-time-to-timezone)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Adjusting timezones on dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-adjust-time-to-timezone)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:adjust-time-to-timezone(
  $value as xs:time?,
  $timezone as xs:dayTimeDuration? := fn:implicit-timezone()
) as xs:time?
```

## Conformance

- **W3C QT4 test suite** (`fn-adjust-time-to-timezone`): 42 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 1 not run here
