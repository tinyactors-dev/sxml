---
title: file:delete
outline: [2, 3]
---

# file:delete

<span class="ref-badge ref-complete">Complete</span>

Deletes a file or an empty directory; with `$recursive` set to `true()`, a directory and everything in it. A path that does not exist is ignored.

- **Specification:** [EXPath File Module 4.0, Manipulation of Files and Directories](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-delete)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:delete($path as xs:string, $recursive as xs:boolean? := fn:false()) as empty-sequence()
```

## When to use it

Use it to clean up temporary output. Because a missing path is not an error, it needs no `file:exists` guard.

## Examples

### A file, then a path that is already gone

```xquery
file:write-text("draft.txt", "x"), file:delete("draft.txt"), file:delete("draft.txt"),
file:exists("draft.txt")
```

sxml prints:

```text
false()
```

### A directory with content needs the flag

```xquery
file:create-dir("build/tmp"), file:write-text("build/tmp/a.o", ""),
file:delete("build", true()), file:exists("build")
```

sxml prints:

```text
false()
```

### Without it, a non-empty directory stays

```xquery
file:create-dir("build/tmp"), file:delete("build")
```

raises `err:is-dir`.

## Notes

- A recursive delete cannot be undone, and an error halfway leaves part of the tree removed.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:delete)`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

## See also

[file:create-dir](/reference/file/create-dir), [file:create-temp-dir](/reference/file/create-temp-dir), [file:move](/reference/file/move), [file:exists](/reference/file/exists)
