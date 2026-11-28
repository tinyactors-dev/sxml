---
title: bin:from-base64url
outline: [2, 3]
---

# bin:from-base64url

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Constructs a binary value from a string in Base64url representation: Base64 with the URL and filename safe alphabet, with or without padding.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-from-base64url)

- **Specification:** [EXPath Binary Module 4.0, Defining constants and conversions](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-from-base64url)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:from-base64url($value as xs:string?) as xs:base64Binary?
```

## Conformance

- **W3C QT4 test suite** (`bin-from-base64url`): 16 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here
