---
title: fn:doc
outline: [2, 3]
---

# fn:doc

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Retrieves a document using a URI supplied as an `xs:string`, and returns the corresponding document node.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-doc)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-doc)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:doc($source as xs:string?, $options as map(*)? := {}) as document-node()?
```

## Conformance

- **W3C QT4 test suite** (`fn-doc`): 74 passed, 0 failed, 0 errors, 1 not run
