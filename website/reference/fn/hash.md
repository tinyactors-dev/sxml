---
title: fn:hash
outline: [2, 3]
---

# fn:hash

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the results of a specified hash, checksum, or cyclic redundancy check function applied to the input.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-hash)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-hash)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:hash(
  $value as (xs:string | xs:hexBinary | xs:base64Binary)?,
  $algorithm as xs:string? := "MD5",
  $options as map(*)? := {}
) as xs:hexBinary?
```

## Conformance

- **W3C QT4 test suite** (`fn-hash`): 54 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 14 passed, 0 failed, 0 not run here
