---
title: fn:siblings
outline: [2, 3]
---

# fn:siblings

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the supplied GNode together with its siblings, in document order.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-siblings)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-siblings)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:siblings($node as node()? := .) as node()*
```

## Conformance

- **W3C QT4 test suite** (`fn-siblings`): 18 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here
