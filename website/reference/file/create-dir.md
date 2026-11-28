---
title: file:create-dir
outline: [2, 3]
---

# file:create-dir

<span class="ref-badge ref-complete">Complete</span>

Creates a directory together with any missing parent directories. A directory that already exists is left as it is.

- **Specification:** [EXPath File Module 4.0, Manipulation of Files and Directories](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-create-dir)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:create-dir($dir as xs:string) as empty-sequence()
```

## When to use it

Call it before writing into a directory that may not exist yet: the write functions create files but not directories. It is safe to call every time.

## Examples

### Parents are created, repeats are harmless

```xquery
file:create-dir("out/2026/11"), file:create-dir("out/2026/11"), file:is-dir("out/2026")
```

sxml prints:

```text
true()
```

### Then write into it

```xquery
file:create-dir("out/reports"), file:write-text("out/reports/day.txt", "ok"), file:list("out", true()) => sort()
```

sxml prints:

```text
"reports/"
"reports/day.txt"
```

### A file in the way

```xquery
file:write-text("out", "x"), file:create-dir("out/reports")
```

raises `err:exists`.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:create-dir)`): 5 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

## See also

[file:create-temp-dir](/reference/file/create-temp-dir), [file:delete](/reference/file/delete), [file:is-dir](/reference/file/is-dir), [file:write-text](/reference/file/write-text)
