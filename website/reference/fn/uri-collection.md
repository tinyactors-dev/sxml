---
title: fn:uri-collection
outline: [2, 3]
---

# fn:uri-collection

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a sequence of `xs:anyURI` values representing the URIs in a URI collection.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-uri-collection)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-uri-collection)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:uri-collection($source as xs:anyURI? := (), $options as map(*)? := {}) as xs:anyURI*
```

## Conformance

- **W3C QT4 test suite** (`fn-uri-collection`): 7 passed, 0 failed, 0 errors, 0 not run
- **Signature differs:** arities: the specification has 0, 1, 2, sxml 0, 1
- **Declared type:** parameter $source: the specification declares xs:anyURI?, sxml xs:string?
