---
title: fn:generate-id
outline: [2, 3]
---

# fn:generate-id

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> This function returns a string that uniquely identifies a given GNode.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-generate-id)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Identifying nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-generate-id)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:generate-id($node as node()? := .) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-generate-id`): 38 passed, 0 failed, 0 errors, 3 not run
