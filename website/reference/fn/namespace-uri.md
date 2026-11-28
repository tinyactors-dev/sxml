---
title: fn:namespace-uri
outline: [2, 3]
---

# fn:namespace-uri

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the namespace URI part of the name of `$node`, as an `xs:anyURI` value.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-namespace-uri)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-namespace-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:namespace-uri($node as xnode()? := .) as xs:anyURI
```

## Conformance

- **W3C QT4 test suite** (`fn-namespace-uri`): 34 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here
