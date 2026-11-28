---
title: fn:uri-collection
outline: [2, 3]
---

# fn:uri-collection

<span class="ref-badge ref-partial">Partial</span>

Returns the URIs of a collection's resources without reading them. For sxml the URI names a directory, and the result is the absolute `file:` URI of each matching file, sorted by path.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-uri-collection)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:uri-collection($source as xs:anyURI? := (), $options as map(*)? := {}) as xs:anyURI*
```

## When to use it

Use it to list files of any kind and choose how to read each one: `select=*.json` with `json-doc`, `select=*.txt` with `unparsed-text`, or `doc` for some and not others. The parameters are those of `collection`: `select=` (default `*.xml`) and `recurse=yes`.

## Examples

### The XML files of a directory, by name

```xquery
file:create-dir("orders"),
file:write("orders/b.xml", <order/>),
file:write("orders/a.xml", <order/>),
file:write-text("orders/notes.txt", "not XML"),
uri-collection("orders") ! file:name(.)
```

sxml prints:

```text
"a.xml"
"b.xml"
```

### Files that are not XML

```xquery
file:create-dir("logs"),
file:write-text("logs/monday.txt", "3 errors"),
file:write-text("logs/tuesday.txt", "1 error"),
uri-collection("logs?select=*.txt") ! unparsed-text(.)
```

sxml prints:

```text
"3 errors"
"1 error"
```

### Subdirectories too

```xquery
file:create-dir("orders/2026"),
file:write("orders/a.xml", <order/>),
file:write("orders/2026/b.xml", <order/>),
uri-collection("orders?recurse=yes") ! substring-after(., "/orders/")
```

sxml prints:

```text
"2026/b.xml"
"a.xml"
```

## Notes

- The URIs are absolute, so they depend on where the directory is; use `file:name` or `tokenize(., "/")[last()]` to show just the file name.
- `uri-collection()` with no argument names the default collection (`--collection=DIR` for the `sxml` command) and raises `FODC0002` when there is none.

## Conformance

- **W3C QT4 test suite** (`fn-uri-collection`): 7 passed, 0 failed, 0 errors, 0 not run
- **Signature differs:** arities: the specification has 0, 1, 2, sxml 0, 1
- **Declared type:** parameter $source: the specification declares xs:anyURI?, sxml xs:string?

## See also

[fn:collection](/reference/fn/collection), [fn:doc](/reference/fn/doc), [fn:unparsed-text](/reference/fn/unparsed-text), [fn:json-doc](/reference/fn/json-doc)
