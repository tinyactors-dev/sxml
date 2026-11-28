---
title: fn:parts-of-dateTime
outline: [2, 3]
---

# fn:parts-of-dateTime

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the components of a value.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parts-of-dateTime)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parts-of-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parts-of-dateTime(
  $value as (xs:dateTime | xs:date | xs:time | xs:gYear | xs:gYearMonth | xs:gMonth | xs:gMonthDay | xs:gDay)?
) as fn:dateTime-record?
```

## Conformance

- **W3C QT4 test suite** (`fn-parts-of-dateTime`): 20 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here
