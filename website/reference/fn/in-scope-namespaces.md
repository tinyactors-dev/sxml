---
title: fn:in-scope-namespaces
outline: [2, 3]
---

# fn:in-scope-namespaces

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the in-scope namespaces of an element node, as a map.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-in-scope-namespaces)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-in-scope-namespaces)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:in-scope-namespaces($element as element()) as map((xs:NCName | enum('')), xs:anyURI)
```

## Conformance

- **W3C QT4 test suite** (`fn-in-scope-namespaces`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here
