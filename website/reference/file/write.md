---
title: file:write
outline: [2, 3]
---

# file:write

<span class="ref-badge ref-complete">Complete</span>

Serializes a value, as `fn:serialize` would, and writes the result to a file, replacing what was there. The options choose the output method (XML by default), indentation, the encoding and the other serialization parameters.

- **Specification:** [EXPath File Module 4.0, Input/Output](https://qt4cg.org/specifications/expath-file-40/Overview.html#func-file-write)
- **Namespace:** `http://expath.org/ns/file`
- **Available in:** XPath, XQuery, XSLT
- **Needs:** `--allow-file-access` on the command line, or the EXPath File feature in the C API

## Signature

```xquery
file:write(
  $file as xs:string,
  $value as item()*,
  $options as (element(output:serialization-parameters) | map(*))? := {}
) as empty-sequence()
```

## When to use it

Use it to save XML, HTML or JSON produced by a query: an element, a document, a map. For a string that must be written exactly as it is, use `file:write-text`, or pass `{ "method": "text" }`.

## Examples

### An element, indented

```xquery
file:write("order.xml", <order id="7"><item sku="A1"/></order>, { "indent": true() }),
file:read-text("order.xml")
```

sxml prints:

```text
"<order id=""7"">
  <item sku=""A1""/>
</order>"
```

### A map as JSON

```xquery
file:write("totals.json", { "orders": 3, "paid": true() }, { "method": "json" }),
file:read-text("totals.json")
```

sxml prints:

```text
"{""orders"":3,""paid"":true}"
```

### Strings are escaped by the XML method

```xquery
file:write("note.txt", "1 < 2"), file:read-text("note.txt"),
file:write("note.txt", "1 < 2", { "method": "text" }), file:read-text("note.txt")
```

sxml prints:

```text
"1 &lt; 2"
"1 < 2"
```

### The directory must exist

```xquery
file:write("out/order.xml", <order/>)
```

raises `err:no-dir`.

## Notes

- A sequence of atomic values is written separated by spaces: `file:write("n.txt", 1 to 3)` writes `1 2 3`.
- The missing parent directory is not created; call `file:create-dir` first.

## Conformance

- **W3C QT4 test suite** (`expath-file (file:write)`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 4 not run here
- **Declared type:** parameter $options: the specification declares (element(output:serialization-parameters) | map(*))?, sxml item()?

## See also

[file:write-text](/reference/file/write-text), [file:append](/reference/file/append), [fn:serialize](/reference/fn/serialize), [file:create-dir](/reference/file/create-dir)
