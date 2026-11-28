---
title: fn:csv-to-xml
outline: [2, 3]
---

# fn:csv-to-xml

<span class="ref-badge ref-complete">Complete</span>

Parses CSV text into XML: a `csv` element with a `row` per row and a `field` per field, all in the `fn` namespace; with a header, each field names its column in a `column` attribute.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on CSV Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-csv-to-xml)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:csv-to-xml($value as xs:string?, $options as map(*)? := {}) as document-node(fn:csv)?
```

## When to use it

Choose it over `parse-csv` when the next step is XML processing: template rules in XSLT, or path expressions such as `//fn:field[@column = "city"]`. It takes the options of `parse-csv`.

## Examples

### Rows and fields as elements

```xquery
csv-to-xml("a,b
c,d")
```

sxml prints:

```text
<csv xmlns="http://www.w3.org/2005/xpath-functions"><rows><row><field>a</field><field>b</field></row><row><field>c</field><field>d</field></row></rows></csv>
```

### With a header, fields name their column

```xquery
csv-to-xml("name,city
Bob,Berlin", { "header": true() })
```

sxml prints:

```text
<csv xmlns="http://www.w3.org/2005/xpath-functions"><columns><column>name</column><column>city</column></columns><rows><row><field column="name">Bob</field><field column="city">Berlin</field></row></rows></csv>
```

### Selecting by column name

```xquery
csv-to-xml("name,city
Bob,Berlin
Alice,Aachen", { "header": true() })//fn:field[@column = "city"] ! string()
```

sxml prints:

```text
"Berlin"
"Aachen"
```

## Notes

- The elements are in `http://www.w3.org/2005/xpath-functions`: paths need the `fn` prefix.

## Conformance

- **W3C QT4 test suite** (`fn-csv-to-xml`): 70 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here

## See also

[fn:parse-csv](/reference/fn/parse-csv), [fn:csv-doc](/reference/fn/csv-doc), [fn:json-to-xml](/reference/fn/json-to-xml)
