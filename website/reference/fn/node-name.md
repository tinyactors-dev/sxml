---
title: fn:node-name
outline: [2, 3]
---

# fn:node-name

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the name of a node, as an `xs:QName`.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-node-name)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-node-name)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:node-name($node as xnode()? := .) as xs:QName?
```

## Conformance

- **W3C QT4 test suite** (`fn-node-name`): 47 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here
