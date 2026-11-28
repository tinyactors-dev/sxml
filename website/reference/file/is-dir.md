---
title: file:is-dir
outline: [2, 3]
---

# file:is-dir

<span class="ref-badge ref-complete">Complete</span>

Tells whether a path names an existing directory. A file, a missing path or one that cannot be checked gives `false`, never an error.

- **Specification:** [EXPath File Module 4.0, File Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-is-dir)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:is-dir($path as xs:string) as xs:boolean
```

## When to use it

Use it to tell the entries that `file:children` or `file:descendants` return apart, or to check a target before `file:copy` or `file:move` puts something into it.

## Examples

### A directory, a file, nothing

```xquery
file:create-dir("out"), file:write-text("out/log.txt", "ok"),
file:is-dir("out"), file:is-dir("out/log.txt"), file:is-dir("missing")
```

sxml prints:

```text
true()
false()
false()
```

### The root is a directory

```xquery
file:is-dir("/")
```

sxml prints:

```text
true()
```

## Notes

- Directory paths that `file:list`, `file:children` and `file:descendants` return end with a separator, so `ends-with($path, file:dir-separator())` tells them apart without another look at the disk.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:is-dir)`): 7 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[file:is-file](/reference/file/is-file), [file:exists](/reference/file/exists), [file:create-dir](/reference/file/create-dir), [file:children](/reference/file/children)
