---
title: file:children
outline: [2, 3]
---

# file:children

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the paths of all files and directories that are located in the given directory.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-children)

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-children)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:children($dir as xs:string) as xs:string*
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:children)`): 4 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here
- **Signature differs:** parameter $dir is $path in sxml
