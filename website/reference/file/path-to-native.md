---
title: file:path-to-native
outline: [2, 3]
---

# file:path-to-native

<span class="ref-badge ref-complete">Complete</span>

Returns the canonical path of an existing file or directory: absolute, in the operating system's form, with `.`, `..` and symbolic links resolved. Directories end with a separator.

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-path-to-native)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:path-to-native($path as xs:string) as xs:string
```

## When to use it

Use it to tell whether two paths name the same file, or to hand a path to another program. Unlike `file:resolve-path`, it looks at the file system: the path must exist, and links are followed to their target.

## Examples

### Two spellings, one file

```xquery
file:create-dir("data"), file:write-text("data/a.txt", "A"),
file:path-to-native("data/a.txt") = file:path-to-native("./data/../data/a.txt")
```

sxml prints:

```text
true()
```

### Relative to the current directory

```xquery
file:create-dir("data"), file:path-to-native("data") = file:current-dir() || "data/"
```

sxml prints:

```text
true()
```

### A file URI is a path too

```xquery
file:path-to-native("file:///")
```

sxml prints:

```text
"/"
```

### The path must exist

```xquery
file:path-to-native("missing.txt")
```

raises `err:not-found`.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:path-to-native)`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[file:resolve-path](/reference/file/resolve-path), [file:path-to-uri](/reference/file/path-to-uri), [file:current-dir](/reference/file/current-dir), [file:exists](/reference/file/exists)
