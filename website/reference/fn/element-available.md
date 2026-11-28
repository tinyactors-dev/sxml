---
title: fn:element-available
outline: [2, 3]
---

# fn:element-available

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Determines whether a particular instruction is or is not available for use. The function is particularly useful for calling within an `[xsl:]use-when` attribute (see ) to test whether a particular is available.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-element-available)

- **Specification:** [XSLT 4.0, Extension Instructions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-element-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:element-available($name as (xs:string | xs:QName)) as xs:boolean
```

## Conformance

- **Test suite:** no test set is named for this function
- **Declared type:** parameter $name: the specification declares (xs:string | xs:QName), sxml xs:anyAtomicType
