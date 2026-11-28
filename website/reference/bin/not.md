---
title: bin:not
outline: [2, 3]
---

# bin:not

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the “bitwise not” of a binary argument.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-not)

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-not)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:not($value as (xs:hexBinary | xs:base64Binary)?) as xs:base64Binary?
```

## Conformance

- **W3C QT4 test suite** (`bin-not`): 5 passed, 0 failed, 0 errors, 0 not run
