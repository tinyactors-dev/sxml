---
title: file:name
outline: [2, 3]
---

# file:name

<span class="ref-badge ref-complete">Complete</span>

Gives the last segment of a path, the name of the file or directory it points to, by looking at the text alone: nothing is resolved or checked on disk.

- **Specification:** [EXPath File Module 4.0, File Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-name)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:name($path as xs:string) as xs:string
```

## When to use it

Use it to label paths that `file:list`, `file:children` or `file:descendants` returned, or to take the file name out of a `file:` URI. It works on any string, so the path need not exist.

## Examples

### Files, directories and roots

```xquery
file:name("reports/2026/summary.csv"), file:name("reports/"), file:name("/")
```

sxml prints:

```text
"summary.csv"
"reports"
""
```

### A file URI is decoded

```xquery
file:name("file:///srv/data/my%20file.txt")
```

sxml prints:

```text
"my file.txt"
```

### No normalization

```xquery
file:name("dir/..")
```

sxml prints:

```text
".."
```

## Notes

- The trailing directory separator is dropped, so the name of a directory is the same with or without it. A root, and the empty string, have the name `""`.
- For the directory part, use `file:parent`, which also makes the path absolute.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:name)`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[file:parent](/reference/file/parent), [file:resolve-path](/reference/file/resolve-path), [file:list](/reference/file/list), [file:children](/reference/file/children)
