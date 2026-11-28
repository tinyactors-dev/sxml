---
title: fn:csv-doc
outline: [2, 3]
---

# fn:csv-doc

<span class="ref-badge ref-complete">Complete</span>

Reads a CSV file at a URI and parses it as `parse-csv` does, returning the record with its `rows` and, with a header, its column names.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on CSV Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-csv-doc)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:csv-doc($source as xs:string?, $options as map(*)? := {}) as fn:parsed-csv-structure-record?
```

## When to use it

The usual way to read a spreadsheet export or a data dump. It takes the options of `parse-csv` (`header`, `separator`, ...).

## Examples

### Summing a column

```xquery
file:write-text("stock.csv", "sku,qty&#10;A1,3&#10;B2,5&#10;"),
sum(csv-doc("stock.csv", { "header": true() })?rows ! xs:integer(?2))
```

sxml prints:

```text
8
```

### A file that is not there

```xquery
csv-doc("missing.csv")
```

raises `err:FOUT1170`.

## Notes

- A final newline in the file adds no row. `csv-doc(())` is the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-csv-doc`): 20 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:parse-csv](/reference/fn/parse-csv), [fn:csv-to-xml](/reference/fn/csv-to-xml), [fn:json-doc](/reference/fn/json-doc), [fn:unparsed-text-lines](/reference/fn/unparsed-text-lines)
