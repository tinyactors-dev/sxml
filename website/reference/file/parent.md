---
title: file:parent
outline: [2, 3]
---

# file:parent

<span class="ref-badge ref-complete">Complete</span>

Returns the absolute path of the directory that contains a path, ending with a separator, or the empty sequence for a root. A relative path is resolved against the current directory first.

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-parent)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:parent($path as xs:string) as xs:string?
```

## When to use it

Use it to write a file next to another one, or to walk up a directory tree until it returns the empty sequence. The path need not exist.

## Examples

### Files and directories

```xquery
file:parent("/srv/shop/orders/42.xml"), file:parent("/srv/shop/orders/")
```

sxml prints:

```text
"/srv/shop/orders/"
"/srv/shop/"
```

### A relative path is made absolute

```xquery
file:parent("report.csv") = file:current-dir()
```

sxml prints:

```text
true()
```

### A root has no parent

```xquery
empty(file:parent("/"))
```

sxml prints:

```text
true()
```

## Notes

- The path is normalized as `file:resolve-path` does it, so `..` segments are removed before the last segment is dropped: `file:parent("a/b/../c")` is the absolute path of `a/`.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:parent)`): 4 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[file:name](/reference/file/name), [file:resolve-path](/reference/file/resolve-path), [file:children](/reference/file/children), [file:current-dir](/reference/file/current-dir)
