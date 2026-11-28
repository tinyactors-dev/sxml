---
title: file:move
outline: [2, 3]
---

# file:move

<span class="ref-badge ref-complete">Complete</span>

Moves or renames a file or a directory. An existing target file is overwritten; an existing target directory receives the source under its own name. Afterwards the source is gone.

- **Specification:** [EXPath File Module 4.0, Manipulation of Files and Directories](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-move)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:move($source as xs:string, $target as xs:string) as empty-sequence()
```

## When to use it

Use it to rename a file, or to publish one atomically: write to a temporary name in the same directory, then move it over the final name, so readers never see a half-written file.

## Examples

### A rename

```xquery
file:write-text("report.tmp", "done"), file:move("report.tmp", "report.txt"),
file:exists("report.tmp"), file:read-text("report.txt")
```

sxml prints:

```text
false()
"done"
```

### Into a directory

```xquery
file:write-text("42.xml", "<order/>"), file:create-dir("done"),
file:move("42.xml", "done"), file:exists("42.xml"), file:list("done")
```

sxml prints:

```text
false()
"42.xml"
```

### A missing source

```xquery
file:move("missing.xml", "done.xml")
```

raises `err:not-found`.

## Where sxml differs from the specification

EXPath File 4.0 creates the missing parent directories of the target. sxml does not yet: create them with `file:create-dir` first.

```xquery
file:write-text("a.txt", "x"), file:move("a.txt", "new/dir/b.txt")
```

sxml today raises `err:io-error`.

## Notes

- Moving a directory into one that already has a subdirectory of the same name raises `file:is-dir`, and into itself `file:cyclic`; unlike `file:copy`, it does not merge.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:move)`): 7 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 3 not run here

## See also

[file:copy](/reference/file/copy), [file:delete](/reference/file/delete), [file:create-dir](/reference/file/create-dir), [file:create-temp-file](/reference/file/create-temp-file)
