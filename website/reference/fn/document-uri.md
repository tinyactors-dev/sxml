---
title: fn:document-uri
outline: [2, 3]
---

# fn:document-uri

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the URI of a resource where a document can be found, if available.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-document-uri)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-document-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:document-uri($node as xnode()? := .) as xs:anyURI?
```

## Conformance

- **W3C QT4 test suite** (`fn-document-uri`): 54 passed, 0 failed, 0 errors, 1 not run
