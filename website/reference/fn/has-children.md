---
title: fn:has-children
outline: [2, 3]
---

# fn:has-children

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `true` if the supplied GNode has one or more child nodes (of any kind).
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-has-children)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-has-children)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:has-children($node as node()? := .) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-has-children`): 46 passed, 0 failed, 0 errors, 2 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here
