---
title: file:append
outline: [2, 3]
---

# file:append

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Appends a serialized value to a file.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-append)

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-append)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:append(
  $file as xs:string,
  $value as item()*,
  $options as (element(output:serialization-parameters) | map(*))? := {}
) as empty-sequence()
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:append)`): 4 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 3 not run here
- **Declared type:** parameter $options: the specification declares (element(output:serialization-parameters) | map(*))?, sxml item()?
