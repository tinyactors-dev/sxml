---
title: fn:map-for-key
outline: [2, 3]
---

# fn:map-for-key

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Delivers the content of a key, for a specific document or subtree, as a map.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-map-for-key)

- **Specification:** [XSLT 4.0, Keys](https://qt4cg.org/specifications/xslt-40/Overview.html#func-map-for-key)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:map-for-key(
  $key-name as (xs:string | xs:QName),
  $top as (document-node() | element())? := /
) as map(xs:anyAtomicType, node()*)
```

## Conformance

- **W3C XSLT 4.0 test suite** (`map-for-key`): 8 passed, 0 failed, 0 errors, 0 not run
