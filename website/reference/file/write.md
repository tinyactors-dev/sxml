---
title: file:write
outline: [2, 3]
---

# file:write

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Writes a serialized value to a file.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-write)

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-write)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:write(
  $file as xs:string,
  $value as item()*,
  $options as (element(output:serialization-parameters) | map(*))? := {}
) as empty-sequence()
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:write)`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 4 not run here
- **Declared type:** parameter $options: the specification declares (element(output:serialization-parameters) | map(*))?, sxml item()?
