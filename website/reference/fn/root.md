---
title: fn:root
outline: [2, 3]
---

# fn:root

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the root of the tree to which `$node` belongs. The function can be applied both to XNodes and to JNodes.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-root)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-root)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:root($node as node()? := .) as node()?
```

## Conformance

- **W3C QT4 test suite** (`fn-root`): 43 passed, 0 failed, 0 errors, 0 not run
