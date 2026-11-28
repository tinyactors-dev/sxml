---
title: file:descendants
outline: [2, 3]
---

# file:descendants

<span class="ref-badge ref-partial">Partial</span>

Returns the paths of every file and directory below a directory, at any depth. Options limit the depth, filter the result, or keep the walk out of subdirectories.

- **Specification:** [EXPath File Module 4.0, Paths](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-descendants)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:descendants($dir as xs:string, $options as map(*)? := {}) as xs:string*
```

## When to use it

Use it to process a whole tree, such as every XML file of a project. Prefer the `recurse` option to `filter` for skipping large subtrees: `filter` only drops entries from the result, while the walk still visits everything below.

## Examples

### A whole tree

```xquery
file:create-dir("site/img"), file:write-text("site/index.html", "<p/>"),
file:write-text("site/img/logo.svg", "<svg/>"),
sort(file:descendants("site"))
```

sxml prints:

```text
"site/img/"
"site/img/logo.svg"
"site/index.html"
```

### Only some files

```xquery
file:create-dir("site/img"), file:write-text("site/index.html", "<p/>"),
file:write-text("site/img/logo.svg", "<svg/>"),
file:descendants("site", { "filter": fn($path) { ends-with($path, ".svg") } })
```

sxml prints:

```text
"site/img/logo.svg"
```

### Skipping a subtree

```xquery
file:create-dir("app/node_modules/x"), file:write-text("app/main.js", ""),
file:write-text("app/node_modules/x/index.js", ""),
sort(file:descendants("app", { "recurse": fn($dir) { not(ends-with($dir, "node_modules/")) } }))
```

sxml prints:

```text
"app/main.js"
"app/node_modules/"
```

### One level only

```xquery
file:create-dir("site/img"), file:write-text("site/img/logo.svg", ""),
file:descendants("site", { "depth": 0 })
```

sxml prints:

```text
"site/img/"
```

## Where sxml differs from the specification

EXPath File 4.0 names the first parameter `$dir`; sxml names it `$path`, so the keyword argument `dir :=` is refused. Pass the directory positionally.

```xquery
file:descendants(dir := ".")
```

sxml today raises `err:XPST0017`.

## Notes

- The order is whatever the file system gives; sort the result when it matters. A missing directory raises `file:not-found`, a file `file:no-dir`.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:descendants)`): 19 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 5 not run here
- **Signature differs:** parameter $dir is $path in sxml

## See also

[file:children](/reference/file/children), [file:list](/reference/file/list), [file:is-file](/reference/file/is-file), [file:is-dir](/reference/file/is-dir)
