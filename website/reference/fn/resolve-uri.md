---
title: fn:resolve-uri
outline: [2, 3]
---

# fn:resolve-uri

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Resolves a relative IRI reference against an absolute IRI.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-resolve-uri)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing URIs](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-resolve-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:resolve-uri($href as xs:string?, $base as xs:string? := ()) as xs:anyURI?
```

## Conformance

- **W3C QT4 test suite** (`fn-resolve-uri`): 49 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here
