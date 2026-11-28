---
title: fn:civil-timezone
outline: [2, 3]
---

# fn:civil-timezone

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the timezone offset from UTC that is in conventional use at a given place and time.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-civil-timezone)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Adjusting timezones on dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-civil-timezone)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:civil-timezone($value as xs:dateTime, $place as xs:string? := ()) as xs:dayTimeDuration
```

## Conformance

- **W3C QT4 test suite** (`fn-civil-timezone`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 4 not run here
