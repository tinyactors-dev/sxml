---
title: fn:type-available
outline: [2, 3]
---

# fn:type-available

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Used to control how a stylesheet behaves if a particular schema type is or is not available in the static context.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-type-available)

- **Specification:** [XSLT 4.0, Extension Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-type-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:type-available($name as (xs:string | xs:QName)) as xs:boolean
```

## Conformance

- **W3C XSLT 4.0 test suite** (`type-available`): 5 passed, 1 failed, 0 errors, 2 not run
- **Declared type:** parameter $name: the specification declares (xs:string | xs:QName), sxml xs:anyAtomicType
