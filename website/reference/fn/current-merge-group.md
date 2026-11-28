---
title: fn:current-merge-group
outline: [2, 3]
---

# fn:current-merge-group

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the group of items currently being processed by an xsl:merge instruction.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-current-merge-group)

- **Specification:** [XSLT 4.0, The Current Merge Group and Key](https://qt4cg.org/specifications/xslt-40/Overview.html#func-current-merge-group)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:current-merge-group($source as xs:string? := ()) as item()*
```

## Conformance

- **W3C XSLT 4.0 test suite** (`merge`): 115 passed, 4 failed, 0 errors, 1 not run
