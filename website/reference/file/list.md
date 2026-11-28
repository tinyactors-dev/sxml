---
title: file:list
outline: [2, 3]
---

# file:list

<span class="ref-badge ref-complete">Complete</span>

Lists the entries of a directory as paths relative to it, optionally the whole tree below it, and optionally only names that match a glob pattern such as `*.xml`.

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-list)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:list(
  $dir as xs:string,
  $recursive as xs:boolean? := fn:false(),
  $pattern as xs:string? := ()
) as xs:string*
```

## When to use it

Use it when names relative to the directory are what you want, for display or to rebuild the same layout elsewhere. To use the entries in further calls, either resolve them with `file:resolve-path($entry, $dir)` or take `file:children` or `file:descendants`, which return paths that include the directory.

## Examples

### Relative paths, directories with a trailing separator

```xquery
file:create-dir("docs/img"), file:write-text("docs/a.txt", "a"),
file:write-text("docs/img/b.txt", "b"),
sort(file:list("docs")), sort(file:list("docs", true()))
```

sxml prints:

```text
"a.txt"
"img/"
"a.txt"
"img/"
"img/b.txt"
```

### A pattern matches names, at every level

```xquery
file:create-dir("docs/img"), file:write-text("docs/a.txt", "a"),
file:write-text("docs/img/b.txt", "b"), file:write-text("docs/img/logo.png", "p"),
sort(file:list("docs", true(), "*.txt"))
```

sxml prints:

```text
"a.txt"
"img/b.txt"
```

### The pattern without recursion

```xquery
file:write-text("a.txt", "a"), file:write-text("ab.txt", "ab"),
file:list(".", pattern := "?.txt")
```

sxml prints:

```text
"a.txt"
```

## Notes

- The pattern is matched against the last segment of each path, with `*` for any run of characters and `?` for one. In sxml the match is case-sensitive: `*.txt` does not match `README.TXT`.
- The order is whatever the file system gives; sort the result when it matters. A missing directory raises `file:not-found`, a file `file:no-dir`.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:list)`): 19 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 3 not run here

## See also

[file:children](/reference/file/children), [file:descendants](/reference/file/descendants), [file:resolve-path](/reference/file/resolve-path), [file:name](/reference/file/name)
