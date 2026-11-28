---
title: file:size
outline: [2, 3]
---

# file:size

<span class="ref-badge ref-complete">Complete</span>

Returns the size of a file in bytes. For a directory it returns 0, or with `$recursive` set to `true()` the total size of every file below it.

- **Specification:** [EXPath File Module 4.0, File Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-size)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:size($path as xs:string, $recursive as xs:boolean? := fn:false()) as xs:integer
```

## When to use it

Use it to skip empty or oversized files before reading them, or with `$recursive` to measure a whole directory tree.

## Examples

### Bytes, not characters

```xquery
file:write-text("note.txt", "café"), file:size("note.txt"), string-length(file:read-text("note.txt"))
```

sxml prints:

```text
5
4
```

### A directory, flat and recursive

```xquery
file:create-dir("logs/old"), file:write-text("logs/a.log", "12345"),
file:write-text("logs/old/b.log", "123"),
file:size("logs"), file:size("logs", true())
```

sxml prints:

```text
0
8
```

### A missing path is an error

```xquery
file:size("missing.log")
```

raises `err:not-found`.

## Notes

- The recursive total counts only the files; the directories themselves add nothing.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:size)`): 7 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[file:last-modified](/reference/file/last-modified), [file:is-file](/reference/file/is-file), [file:read-binary](/reference/file/read-binary), [file:descendants](/reference/file/descendants)
