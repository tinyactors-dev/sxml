---
title: file:is-file
outline: [2, 3]
---

# file:is-file

<span class="ref-badge ref-complete">Complete</span>

Tells whether a path names an existing regular file. A directory, a missing path or one that cannot be checked gives `false`, never an error.

- **Specification:** [EXPath File Module 4.0, File Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-is-file)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:is-file($path as xs:string) as xs:boolean
```

## When to use it

Use it before `file:read-text` or `file:read-binary` when a directory may sit where a file is expected, or to keep only files from a listing.

## Examples

### A file, a directory, nothing

```xquery
file:create-dir("in"), file:write-text("in/order.xml", "<order/>"),
file:is-file("in/order.xml"), file:is-file("in"), file:is-file("in/missing.xml")
```

sxml prints:

```text
true()
false()
false()
```

### Only the files of a directory tree

```xquery
file:create-dir("in/2026"), file:write-text("in/2026/a.xml", "<a/>"),
file:descendants("in")[file:is-file(.)]
```

sxml prints:

```text
"in/2026/a.xml"
```

## Conformance

- **W3C QT4 test suite** (`expath-file (file:is-file)`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[file:is-dir](/reference/file/is-dir), [file:exists](/reference/file/exists), [file:size](/reference/file/size), [file:descendants](/reference/file/descendants)
