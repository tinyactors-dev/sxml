---
title: file:resolve-path
outline: [2, 3]
---

# file:resolve-path

<span class="ref-badge ref-partial">Partial</span>

Turns a path into a normalized absolute one: a relative path is resolved against `$base` or the current directory, and `.` and `..` segments are removed. The path need not exist.

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-resolve-path)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:resolve-path($path as xs:string, $base as xs:string? := ()) as xs:string
```

## When to use it

Use it to make the relative names `file:list` returns usable, by resolving them against the listed directory, or to compare paths from different sources. For the canonical path of an existing file, with symbolic links followed, use `file:path-to-native`.

## Examples

### Against a base directory

```xquery
file:resolve-path("hilda/notes.txt", "/home/"), file:resolve-path("../hilda/./notes.txt", "/home/sam/")
```

sxml prints:

```text
"/home/hilda/notes.txt"
"/home/hilda/notes.txt"
```

### A base without a trailing separator is a file

```xquery
file:resolve-path("data.bin", "/srv/import"), file:resolve-path("data.bin", "/srv/import/")
```

sxml prints:

```text
"/srv/data.bin"
"/srv/import/data.bin"
```

### Entries of a listing

```xquery
file:create-dir("in"), file:write-text("in/a.txt", "A"),
file:list("in") ! file:resolve-path(., file:resolve-path("in")) ! file:read-text(.)
```

sxml prints:

```text
"A"
```

### The base must be absolute

```xquery
file:resolve-path("a.txt", "in/")
```

raises `err:is-relative`.

## Where sxml differs from the specification

EXPath File 4.0 keeps the trailing separator of a path that does not exist (`/srv/x/`). sxml drops it.

```xquery
file:resolve-path("x/", "/srv/")
```

sxml today prints:

```text
"/srv/x"
```

## Notes

- An absolute `$path` ignores `$base`. A path that names an existing directory gets a trailing separator, so the result can serve as the `$base` of a further call.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:resolve-path)`): 2 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 1 failed, 3 not run here

::: details The specification's examples that fail
```xquery
file:resolve-path('C:/missing/')
```

The specification expects:

```text
'C:\missing\'
```

sxml gives:

```text
FAIL "/tmp/sxml-reference-9r6_jzyk/C:/missing" <> "C:\missing\"
```

:::

## See also

[file:path-to-native](/reference/file/path-to-native), [file:path-to-uri](/reference/file/path-to-uri), [file:is-absolute](/reference/file/is-absolute), [file:current-dir](/reference/file/current-dir), [file:list](/reference/file/list)
