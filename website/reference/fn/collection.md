---
title: fn:collection
outline: [2, 3]
---

# fn:collection

<span class="ref-badge ref-complete">Complete</span>

Returns the items of a collection named by a URI. In the CLI a collection names a local directory. By default it contains the XML documents in that directory, sorted by path.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-collection)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:collection($source as xs:anyURI? := (), $options as map(*)? := {}) as item()*
```

## When to use it

Supply an options map to select resources before opening them. `recursive` includes subdirectories. `match` and `match-flags` apply an XPath regular expression to each absolute URI. The CLI also accepts the older URI parameters `select=GLOB`, `recurse=yes` and `on-error=ignore`. A regex or parser option admits all extensions unless the URI supplies a glob.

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
- The library selects a reader from the media type or extension. Use `file-extensions` to override a media type, for example `{ "json": "text/plain" }`. Each reader uses the corresponding `xml-options`, `json-options`, `text-options`, `html-options` or `csv-options` map.
- Use `ignore-errors: true()` to skip members that fail to load or parse. By default a failed member raises its reader’s error. Repeated calls with the same URI, options and context reuse the result during an evaluation unless `stable` is set to `false()`.
- The vendored QT4 wrong-arity case uses two strings. In Functions and Operators 4.0 the second argument is an options map, so that call raises `XPTY0004` (Tinyactors #42).

## Conformance

- **W3C QT4 test suite** (`fn-collection`): 31 passed, 0 failed, 0 errors, 1 wrong error codes, 1 not run

## See also

[fn:uri-collection](/reference/fn/uri-collection), [fn:doc](/reference/fn/doc), [fn:document-uri](/reference/fn/document-uri)
