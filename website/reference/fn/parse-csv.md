---
title: fn:parse-csv
outline: [2, 3]
---

# fn:parse-csv

<span class="ref-badge ref-complete">Complete</span>

Parses CSV text into a record: `rows` holds one array of strings per row and `get(row, column)` reads one field; with a header, `columns` holds the names and `column-index` maps a name to its position.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on CSV Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-csv)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-csv($value as xs:string?, $options as map(*)? := {}) as fn:parsed-csv-structure-record?
```

## When to use it

Use it for spreadsheet exports and other comma- (or semicolon-, or tab-) separated data held in a string; `csv-doc` reads a file and `csv-to-xml` gives elements instead. Set `"header": true()` to address columns by name rather than by position.

## Examples

### Rows as arrays of strings

```xquery
parse-csv("sku,qty
A1,3
B2,5")?rows
```

sxml prints:

```text
["sku","qty"]
["A1","3"]
["B2","5"]
```

### A header row gives names

```xquery
let $csv := parse-csv("name,city&#10;Bob,Berlin&#10;Alice,Aachen", { "header": true() })
return ($csv?columns, $csv?get(2, "city"))
```

sxml prints:

```text
"name"
"city"
"Aachen"
```

### Another separator, and a quoted field

```xquery
parse-csv('Bob;"Berlin; Mitte";10115', { "separator": ";" })?rows
```

sxml prints:

```text
["Bob","Berlin; Mitte","10115"]
```

### A quote that is not closed

```xquery
parse-csv('a,"b')
```

raises `err:FOCV0001`.

## Notes

- Every field is an `xs:string`: cast to a number yourself (`xs:integer($row?2)`). With a header, `rows` holds only the data rows. CR and CRLF line endings are treated as LF.
- `select-columns` picks and reorders columns (`(3, 1)`), and `trim-whitespace` strips leading and trailing whitespace (tabs too) from unquoted fields. A separator or quote option that is not a single character raises `FOCV0002`.

## Conformance

- **W3C QT4 test suite** (`fn-parse-csv`): 124 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 16 passed, 0 failed, 0 not run here

## See also

[fn:csv-doc](/reference/fn/csv-doc), [fn:csv-to-xml](/reference/fn/csv-to-xml), [fn:parse-json](/reference/fn/parse-json), [fn:tokenize](/reference/fn/tokenize)
