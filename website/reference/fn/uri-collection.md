---
title: fn:uri-collection
outline: [2, 3]
---

# fn:uri-collection

<span class="ref-badge ref-complete">Complete</span>

Returns the URIs of a collection's resources without reading them. For sxml the URI names a directory, and the result is the absolute `file:` URI of each matching file, sorted by path.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-uri-collection)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:uri-collection($source as xs:anyURI? := (), $options as map(*)? := {}) as xs:anyURI*
```

## When to use it

Use `recursive: true()` to include subdirectories. Match absolute URIs with `match` and `match-flags` as in `fn:matches`. The CLI still accepts the `select=` glob and `recurse=yes` URI parameters. Without a glob or a regex, the CLI lists `.xml` files by default.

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
uri-collection("orders", { "recursive": true() }) ! substring-after(., "/orders/")
```

sxml prints:

```text
"2026/b.xml"
"a.xml"
```

## Notes

- The URIs are absolute, so they depend on where the directory is; use `file:name` or `tokenize(., "/")[last()]` to show just the file name.
- `uri-collection()` with no argument names the default collection (`--collection=DIR` for the `sxml` command) and raises `FODC0002` when there is none.
- The vendored QT4 wrong-arity case uses two strings. In Functions and Operators 4.0 the second argument is an options map, so that call raises `XPTY0004` (Tinyactors #42).

## Conformance

- **W3C QT4 test suite** (`fn-uri-collection`): 6 passed, 0 failed, 0 errors, 1 wrong error codes, 0 not run

## See also

[fn:collection](/reference/fn/collection), [fn:doc](/reference/fn/doc), [fn:unparsed-text](/reference/fn/unparsed-text), [fn:json-doc](/reference/fn/json-doc)
