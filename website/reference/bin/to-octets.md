---
title: bin:to-octets
outline: [2, 3]
---

# bin:to-octets

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns binary data as a sequence of integer octets.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-to-octets)

- **Specification:** [EXPath Binary Module 4.0, Defining constants and conversions](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-to-octets)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:to-octets($value as (xs:hexBinary | xs:base64Binary)) as xs:unsignedByte*
```

## Conformance

- **W3C QT4 test suite** (`bin-to-octets`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here
