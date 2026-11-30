---
title: fn:parse-json
outline: [2, 3]
---

# fn:parse-json

<span class="ref-badge ref-complete">Complete</span>

Parses a JSON text into XDM values: objects become maps, arrays become arrays, strings `xs:string`, numbers `xs:double`, `true` and `false` booleans, and `null` the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JSON Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-json)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-json($value as xs:string?, $options as map(*)? := {}) as item()?
```

## When to use it

Use it for JSON held in a string, such as an API response or a field in a document; `json-doc` reads a file. Navigate the result with the lookup operator: `?items?*?sku`. When you want XML elements to match with templates instead, use `json-to-xml`.

## Examples

### Objects, arrays and lookups

```xquery
parse-json('{"id": 7, "items": [{"sku": "A1"}, {"sku": "B2"}]}')?items?*?sku
```

sxml prints:

```text
"A1"
"B2"
```

### Numbers are doubles, and null is empty

```xquery
parse-json('{"price": 1.50, "note": null}')
```

sxml prints:

```text
{"price":1.5e0,"note":()}
```

### Keeping decimals exact

```xquery
parse-json('[7, 1.50, 1e3]', { "number-format": "adaptive" })
```

sxml prints:

```text
[7,1.5,1.0e3]
```

### A value for null that does not vanish

```xquery
parse-json('[1, null, 3]', { "null": "NULL" })
```

sxml prints:

```text
[1.0e0,"NULL",3.0e0]
```

### Not JSON

```xquery
parse-json("{id: 7}")
```

raises `err:FOJS0001`.

## Notes

- Because `null` is the empty sequence, `?*` over an array drops nulls and shifts the positions after them; the `null` option gives them a value. `"number-format": "decimal"` reads every number as `xs:decimal`, so large integers keep all their digits.
- A key repeated in one object keeps its first value; set `"duplicates": "reject"` to raise `FOJS0003` instead, or `"use-last"`. The keys keep the order of the input.

## Conformance

- **W3C QT4 test suite** (`fn-parse-json`): 190 passed, 0 failed, 0 errors, 1 wrong error codes, 12 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here

## See also

[fn:json-doc](/reference/fn/json-doc), [fn:json-to-xml](/reference/fn/json-to-xml), [fn:serialize](/reference/fn/serialize), [fn:parse-csv](/reference/fn/parse-csv)
