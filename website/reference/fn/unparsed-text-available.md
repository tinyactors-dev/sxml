---
title: fn:unparsed-text-available
outline: [2, 3]
---

# fn:unparsed-text-available

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Allows an application to determine whether a call on `fn:unparsed-text` with particular arguments would succeed.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unparsed-text-available)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unparsed-text-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:unparsed-text-available(
  $source as xs:string?,
  $options as (xs:string | map(*))? := {}
) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-unparsed-text-available`): 57 passed, 0 failed, 0 errors, 6 not run
