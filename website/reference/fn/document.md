---
title: fn:document
outline: [2, 3]
---

# fn:document

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Provides access to XML documents identified by a URI.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-document)

- **Specification:** [XSLT 4.0, Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-document)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:document(
  $uri-sequence as item()*,
  $options as (map(*)|node())? := map{}
) as node()*
```

## Conformance

- **W3C XSLT 4.0 test suite** (`document`): 95 passed, 4 failed, 0 errors, 0 not run
- **Declared type:** parameter $options: the specification declares (map(*)|node())?, sxml (node() | map(*))?
