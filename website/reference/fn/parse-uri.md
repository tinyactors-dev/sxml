---
title: fn:parse-uri
outline: [2, 3]
---

# fn:parse-uri

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Parses the URI provided and returns a map of its parts.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-uri)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Parsing and building URIs](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-uri($value as xs:string?, $options as map(*)? := {}) as fn:uri-structure-record?
```

## Conformance

- **W3C QT4 test suite** (`fn-parse-uri`): 74 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here
