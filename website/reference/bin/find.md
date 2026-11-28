---
title: bin:find
outline: [2, 3]
---

# bin:find

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the position of the first occurrence of `$search` within `$value`, starting at `$offset`.
>
> — the summary in [EXPath Binary 4.0](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-find)

- **Specification:** [EXPath Binary Module 4.0, Basic operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-find)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:find(
  $value as (xs:hexBinary | xs:base64Binary)?,
  $offset as xs:integer,
  $search as (xs:hexBinary | xs:base64Binary)
) as xs:integer?
```

## Conformance

- **W3C QT4 test suite** (`bin-find`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
