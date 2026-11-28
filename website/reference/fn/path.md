---
title: fn:path
outline: [2, 3]
---

# fn:path

<span class="ref-badge ref-complete">Complete</span>

Returns an XPath expression, as a string, that selects a node from the root of its tree: `/Q{}order[1]/Q{}item[2]`. Options make it shorter (prefixes, lexical names, no positions) or relative to an ancestor.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-path)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:path($node as node()? := ., $options as map(*)? := {}) as xs:string?
```

## When to use it

Use it in error reports and diffs to say exactly which node is meant. The default form, with `Q{uri}` names and positions, is unambiguous; for output a person reads, `{ "lexical": true() }` gives plain names, and `{ "indexes": false() }` drops the positions.

## Examples

### The default form: expanded names and positions

```xquery
path(parse-xml("<order><item/><item><sku>A</sku></item></order>")//sku)
```

sxml prints:

```text
"/Q{}order[1]/Q{}item[2]/Q{}sku[1]"
```

### Prefixes from a namespace map

```xquery
path(parse-xml('<o xmlns="urn:x"><i n="1"/></o>')//@n, { "namespaces": { "x": "urn:x" } })
```

sxml prints:

```text
"/x:o[1]/x:i[1]/@n"
```

### Relative to an ancestor, without positions

```xquery
let $doc := parse-xml("<order><item><sku>A</sku></item></order>")
return path($doc//sku, { "origin": $doc/order, "indexes": false() })
```

sxml prints:

```text
"Q{}item/Q{}sku"
```

### A tree without a document node starts with root()

```xquery
path(<order><item/></order>/item, { "lexical": true() })
```

sxml prints:

```text
"fn:root()/item[1]"
```

## Notes

- An `origin` that is not an ancestor of the node raises `FOPA0001`. A document node gives `"/"`.

## Conformance

- **W3C QT4 test suite** (`fn-path`): 64 passed, 0 failed, 0 errors, 3 not run
- **The specification's examples:** 21 passed, 0 failed, 0 not run here

## See also

[fn:name](/reference/fn/name), [fn:root](/reference/fn/root), [fn:location](/reference/fn/location), [fn:generate-id](/reference/fn/generate-id)
