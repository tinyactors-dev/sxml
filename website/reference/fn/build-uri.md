---
title: fn:build-uri
outline: [2, 3]
---

# fn:build-uri

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Constructs a URI from the parts provided.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-build-uri)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Parsing and building URIs](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-build-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:build-uri($parts as fn:uri-structure-record, $options as map(*)? := {}) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-build-uri`): 48 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here
