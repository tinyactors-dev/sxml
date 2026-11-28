---
title: fn:collection
outline: [2, 3]
---

# fn:collection

<span class="ref-badge ref-partial">Partial</span>

Returns the documents of a collection named by a URI. For sxml the URI names a directory, and the result is the document node of every `.xml` file in it, sorted by file name.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-collection)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:collection($source as xs:anyURI? := (), $options as map(*)? := {}) as item()*
```

## When to use it

Use it to process a set of files in one query: every order in a folder, every chapter of a book. Parameters after `?`, separated by `;`, choose the files: `select=*.xhtml` changes the file pattern (default `*.xml`), `recurse=yes` takes subdirectories too. `uri-collection` gives the URIs without parsing the files.

## Examples

### Every XML file of a directory

```xquery
file:create-dir("orders"),
file:write("orders/b.xml", <order id="2"/>),
file:write("orders/a.xml", <order id="1"/>),
file:write-text("orders/notes.txt", "not XML"),
collection("orders")/order/@id/string()
```

sxml prints:

```text
"1"
"2"
```

### The same nodes as doc

```xquery
file:create-dir("orders"),
file:write("orders/a.xml", <order/>),
doc("orders/a.xml") is collection("orders")[1]
```

sxml prints:

```text
true()
```

### A directory that does not exist

```xquery
collection("no-such-directory")
```

raises `err:FODC0002`.

## Notes

- `collection()` with no argument is the default collection, which the `sxml` command takes from `--collection=DIR`; without that option it raises `FODC0002`.
- A file the selection takes that is not well-formed XML makes the whole call fail with `FODC0002`; narrow the selection with `select=` when the directory holds other files.

## Conformance

- **W3C QT4 test suite** (`fn-collection`): 32 passed, 0 failed, 0 errors, 1 not run
- **Signature differs:** arities: the specification has 0, 1, 2, sxml 0, 1
- **Declared type:** parameter $source: the specification declares xs:anyURI?, sxml xs:string?

## See also

[fn:uri-collection](/reference/fn/uri-collection), [fn:doc](/reference/fn/doc), [fn:document-uri](/reference/fn/document-uri)
