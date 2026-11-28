---
title: bin:pad-left
outline: [2, 3]
---

# bin:pad-left

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a binary value created by padding `$value` on the left with `$count` occurrences of `$octet`.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-pad-left)

- **Specification:** [EXPath Binary Module 4.0, Basic operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-pad-left)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:pad-left(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $count as xs:integer,
  $octet as xs:unsignedByte? := 0
) as xs:base64Binary?
```

## Conformance

- **W3C QT4 test suite** (`bin-pad-left`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here
