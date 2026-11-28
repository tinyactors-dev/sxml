---
title: fn:unparsed-entity-uri
outline: [2, 3]
---

# fn:unparsed-entity-uri

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the URI (system identifier) of an unparsed entity
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-unparsed-entity-uri)

- **Specification:** [XSLT 4.0, Miscellaneous Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-unparsed-entity-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:unparsed-entity-uri($entity-name as xs:string, $doc as node() := .) as xs:anyURI
```

## Conformance

- **W3C XSLT 4.0 test suite** (`unparsed-entity-uri`): 12 passed, 0 failed, 0 errors, 0 not run
