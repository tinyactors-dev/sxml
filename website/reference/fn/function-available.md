---
title: fn:function-available
outline: [2, 3]
---

# fn:function-available

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Determines whether a particular function is or is not available for use. The function is particularly useful for calling within an `[xsl:]use-when` attribute (see ) to test whether a particular is available.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-function-available)

- **Specification:** [XSLT 4.0, Extension Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-function-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:function-available($name as (xs:string | xs:QName), $arity as xs:integer? := ()) as xs:boolean
```

## Conformance

- **W3C XSLT 4.0 test suite** (`function-available`): 12 passed, 0 failed, 0 errors, 2 not run
- **Declared type:** parameter $name: the specification declares (xs:string | xs:QName), sxml xs:anyAtomicType
