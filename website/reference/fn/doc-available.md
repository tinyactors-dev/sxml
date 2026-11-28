---
title: fn:doc-available
outline: [2, 3]
---

# fn:doc-available

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> The function returns `true` if and only if the function call `fn:doc($source, $options)` would return a document node.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-doc-available)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-doc-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:doc-available($source as xs:string?, $options as map(*)? := {}) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-doc-available`): 43 passed, 1 failed, 0 errors, 3 not run
