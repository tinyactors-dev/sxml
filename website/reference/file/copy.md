---
title: file:copy
outline: [2, 3]
---

# file:copy

<span class="ref-badge ref-complete">Complete</span>

Copies a file, or a directory with everything in it, to a target path. An existing target file is overwritten; an existing target directory receives the copy under the source's name.

- **Specification:** [EXPath File Module 4.0, Manipulation of Files and Directories](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-copy)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:copy($source as xs:string, $target as xs:string) as empty-sequence()
```

## When to use it

Use it for backups and for staging files before a transformation writes over them. Missing parent directories of the target are created, and nothing asks before a file is overwritten, so choose the target with care.

## Examples

### A file under a new name

```xquery
file:write-text("order.xml", "<order/>"), file:copy("order.xml", "backup/order-1.xml"),
file:read-text("backup/order-1.xml"), file:exists("order.xml")
```

sxml prints:

```text
"<order/>"
true()
```

### Into an existing directory

```xquery
file:write-text("order.xml", "<order/>"), file:create-dir("archive"),
file:copy("order.xml", "archive"), file:list("archive")
```

sxml prints:

```text
"order.xml"
```

### A directory tree

```xquery
file:create-dir("site/img"), file:write-text("site/img/logo.svg", "<svg/>"),
file:copy("site", "public"), sort(file:list("public", true()))
```

sxml prints:

```text
"img/"
"img/logo.svg"
```

### Not into itself

```xquery
file:create-dir("site/img"), file:copy("site", "site/img/copy")
```

raises `err:cyclic`.

## Notes

- When the target directory already holds a directory of the source's name, the two are merged: files of the same name are overwritten, other entries kept. A missing source raises `file:not-found`.
- There is no rollback: an error halfway leaves what was already copied.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:copy)`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 3 not run here

## See also

[file:move](/reference/file/move), [file:delete](/reference/file/delete), [file:create-dir](/reference/file/create-dir), [file:list](/reference/file/list)
