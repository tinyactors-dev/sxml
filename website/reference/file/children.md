---
title: file:children
outline: [2, 3]
---

# file:children

<span class="ref-badge ref-partial">Partial</span>

Returns the paths of the files and directories directly inside a directory, each made of the directory path and the entry's name; directory paths end with a separator.

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-children)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:children($dir as xs:string) as xs:string*
```

## When to use it

Use it when the result is passed straight to other `file:` functions: each path can be read or tested as it is. For names relative to the directory, or a name pattern, use `file:list`; to go down the tree, `file:descendants`.

## Examples

### Paths you can use directly

```xquery
file:create-dir("inbox/archive"), file:write-text("inbox/1.eml", "Hi"),
sort(file:children("inbox")), file:children("inbox")[file:is-file(.)] ! file:read-text(.)
```

sxml prints:

```text
"inbox/1.eml"
"inbox/archive/"
"Hi"
```

### A file is not a directory

```xquery
file:write-text("1.eml", "Hi"), file:children("1.eml")
```

raises `err:no-dir`.

## Where sxml differs from the specification

EXPath File 4.0 names the parameter `$dir`; sxml names it `$path`, so the keyword argument `dir :=` is refused. Pass the directory positionally.

```xquery
file:children(dir := ".")
```

sxml today raises `err:XPST0017`.

## Notes

- The order is whatever the file system gives; sort the result when order matters. `.` and `..` are never returned.
- The paths keep the form of the argument: `file:children("./inbox")` returns paths starting with `./inbox/`. A missing directory raises `file:not-found`.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:children)`): 4 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here
- **Signature differs:** parameter $dir is $path in sxml

## See also

[file:list](/reference/file/list), [file:descendants](/reference/file/descendants), [file:parent](/reference/file/parent), [file:is-dir](/reference/file/is-dir)
