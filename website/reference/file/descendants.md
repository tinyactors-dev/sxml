---
title: file:descendants
outline: [2, 3]
---

# file:descendants

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the paths of all files and directories that are located in the given directory and its subdirectories.
>
> — the summary in [EXPath File 4.0](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-descendants)

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-descendants)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:descendants($dir as xs:string, $options as map(*)? := {}) as xs:string*
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:descendants)`): 19 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 5 not run here
- **Signature differs:** parameter $dir is $path in sxml
