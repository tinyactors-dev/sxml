---
title: file:base-dir
outline: [2, 3]
---

# file:base-dir

<span class="ref-badge ref-complete">Complete</span>

Returns the directory of the query's static base URI as an absolute path, ending with a separator, or the empty sequence when that URI is not a `file:` URI or is not set.

- **Specification:** [EXPath File Module 4.0, System Properties](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-base-dir)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:base-dir() as xs:string?
```

## When to use it

Use it to find files that ship with a query, such as a lookup table next to it, when the query's static base URI is its own location, for example one set with `declare base-uri`. For paths given by the user on the command line, the current directory (`file:current-dir`) is usually what is meant.

## Examples

### The directory of the base URI

```xquery
declare base-uri "file:///srv/app/main.xq";
file:base-dir()
```

sxml prints:

```text
"/srv/app/"
```

### A base URI that names a directory

```xquery
declare base-uri "file:///srv/app/";
file:base-dir()
```

sxml prints:

```text
"/srv/app/"
```

### No file directory

```xquery
declare base-uri "https://example.com/queries/main.xq";
empty(file:base-dir())
```

sxml prints:

```text
true()
```

## Notes

- With `sxml xquery` and `sxml xpath` the static base URI is the current directory, even for a query read from a file in another directory, so there `file:base-dir()` equals `file:current-dir()` unless the query declares another base URI.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:base-dir)`): 1 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[file:current-dir](/reference/file/current-dir), [fn:static-base-uri](/reference/fn/static-base-uri), [file:resolve-path](/reference/file/resolve-path)
