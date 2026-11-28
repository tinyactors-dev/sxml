---
title: fn:base-uri
outline: [2, 3]
---

# fn:base-uri

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the base URI of a node.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-base-uri)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-base-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:base-uri($node as xnode()? := .) as xs:anyURI?
```

## Conformance

- **W3C QT4 test suite** (`fn-base-uri`): 82 passed, 0 failed, 0 errors, 1 not run
