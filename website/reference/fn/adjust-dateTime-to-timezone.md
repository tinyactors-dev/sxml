---
title: fn:adjust-dateTime-to-timezone
outline: [2, 3]
---

# fn:adjust-dateTime-to-timezone

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Adjusts an `xs:dateTime` value to a specific timezone, or to no timezone at all.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-adjust-dateTime-to-timezone)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Adjusting timezones on dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-adjust-dateTime-to-timezone)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:adjust-dateTime-to-timezone(
  $value as xs:dateTime?,
  $timezone as xs:dayTimeDuration? := fn:implicit-timezone()
) as xs:dateTime?
```

## Conformance

- **W3C QT4 test suite** (`fn-adjust-dateTime-to-timezone`): 50 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 1 not run here
