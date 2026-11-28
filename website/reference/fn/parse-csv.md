---
title: fn:parse-csv
outline: [2, 3]
---

# fn:parse-csv

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Parses CSV data, returning the results in the form of a record containing information about the names in the header, as well as the data itself.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-csv)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on CSV Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-csv)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-csv($value as xs:string?, $options as map(*)? := {}) as fn:parsed-csv-structure-record?
```

## Conformance

- **W3C QT4 test suite** (`fn-parse-csv`): 124 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 16 passed, 0 failed, 0 not run here
