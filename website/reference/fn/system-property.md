---
title: fn:system-property
outline: [2, 3]
---

# fn:system-property

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the value of a system property
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-system-property)

- **Specification:** [XSLT 4.0, Miscellaneous Additional Functions](https://qt4cg.org/specifications/xslt-40/Overview.html#func-system-property)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:system-property($name as (xs:string | xs:QName)) as xs:string
```

## Conformance

- **W3C XSLT 4.0 test suite** (`system-property`): 23 passed, 0 failed, 0 errors, 6 not run
- **Declared type:** parameter $name: the specification declares (xs:string | xs:QName), sxml xs:anyAtomicType
