---
title: bin:to-base64url
outline: [2, 3]
---

# bin:to-base64url

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the Base64url representation of a binary value: Base64 with the URL and filename safe alphabet, and without padding.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-to-base64url)

- **Specification:** [EXPath Binary Module 4.0, Defining constants and conversions](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-to-base64url)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:to-base64url($value as (xs:hexBinary | xs:base64Binary)?) as xs:string?
```

## Conformance

- **W3C QT4 test suite** (`bin-to-base64url`): 10 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
