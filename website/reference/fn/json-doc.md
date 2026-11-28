---
title: fn:json-doc
outline: [2, 3]
---

# fn:json-doc

<span class="ref-badge ref-complete">Complete</span>

Reads a JSON file at a URI and parses it as `parse-json` does, returning maps, arrays and atomic values.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JSON Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-json-doc)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:json-doc($source as xs:string?, $options as map(*)? := {}) as item()?
```

## When to use it

The JSON counterpart of `doc`: a configuration file, a data export, a fixture for a test. It takes the options of `parse-json`.

## Examples

### Reading a field of every array member

```xquery
file:write-text("order.json", '{"id": 7, "items": [{"sku": "A1"}, {"sku": "B2"}]}'),
json-doc("order.json")?items?*?sku
```

sxml prints:

```text
"A1"
"B2"
```

### A file that is not there

```xquery
json-doc("missing.json")
```

raises `err:FOUT1170`.

## Notes

- A missing or unreadable file raises `FOUT1170`; a file that is not JSON raises `FOJS0001`. `json-doc(())` is the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-json-doc`): 77 passed, 0 failed, 0 errors, 4 not run

## See also

[fn:parse-json](/reference/fn/parse-json), [fn:doc](/reference/fn/doc), [fn:unparsed-text](/reference/fn/unparsed-text), [fn:csv-doc](/reference/fn/csv-doc)
