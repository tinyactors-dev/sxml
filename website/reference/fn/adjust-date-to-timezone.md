---
title: fn:adjust-date-to-timezone
outline: [2, 3]
---

# fn:adjust-date-to-timezone

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Adjusts an `xs:date` value to a specific timezone, or to no timezone at all; the result is the date in the target timezone that contains the starting instant of the supplied date.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-adjust-date-to-timezone)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Adjusting timezones on dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-adjust-date-to-timezone)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:adjust-date-to-timezone(
  $value as xs:date?,
  $timezone as xs:dayTimeDuration? := fn:implicit-timezone()
) as xs:date?
```

## Conformance

- **W3C QT4 test suite** (`fn-adjust-date-to-timezone`): 41 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 2 not run here
