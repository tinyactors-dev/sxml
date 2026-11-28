---
title: fn:in-scope-prefixes
outline: [2, 3]
---

# fn:in-scope-prefixes

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the prefixes of the in-scope namespaces for an element node.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-in-scope-prefixes)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-in-scope-prefixes)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:in-scope-prefixes($element as element()) as xs:string*
```

## Conformance

- **W3C QT4 test suite** (`fn-in-scope-prefixes`): 62 passed, 0 failed, 0 errors, 0 not run
