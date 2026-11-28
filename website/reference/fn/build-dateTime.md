---
title: fn:build-dateTime
outline: [2, 3]
---

# fn:build-dateTime

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Constructs a value from the values of its components.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-build-dateTime)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Constructing a dateTime](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-build-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:build-dateTime($value as fn:dateTime-record?) as (xs:dateTime | xs:date | xs:time | xs:gYear | xs:gYearMonth | xs:gMonth | xs:gMonthDay | xs:gDay)?
```

## Conformance

- **W3C QT4 test suite** (`fn-build-dateTime`): 91 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
- **Declared type:** parameter $value: the specification declares fn:dateTime-record?, sxml map(*)?
