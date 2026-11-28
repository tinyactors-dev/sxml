---
title: fn:dateTime
outline: [2, 3]
---

# fn:dateTime

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns an `xs:dateTime` value created by combining an `xs:date` and an `xs:time`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-dateTime)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Constructing a dateTime](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:dateTime($date as xs:date?, $time as xs:time?) as xs:dateTime?
```

## Conformance

- **W3C QT4 test suite** (`fn-dateTime`): 52 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here
