---
title: fn:document-uri
outline: [2, 3]
---

# fn:document-uri

<span class="ref-badge ref-complete">Complete</span>

Returns the URI a document node was loaded from, or the empty sequence for anything else: a document built in the query or parsed from a string, or a node that is not a document node.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-document-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:document-uri($node as xnode()? := .) as xs:anyURI?
```

## When to use it

Use it to report which file a node came from, as in `document-uri(root($node))`. To resolve relative links inside the document, use `base-uri`, which also follows `xml:base`.

## Examples

### A document read with doc()

```xquery
file:write-text("order.xml", "<order/>"),
ends-with(document-uri(doc("order.xml")), "/order.xml")
```

sxml prints:

```text
true()
```

### Documents without a location, and other nodes

```xquery
document-uri(parse-xml("<a/>")), document-uri(document { <a/> }), document-uri(<a/>)
```

sxml prints:

```text

```

## Notes

- The argument must be a node: `document-uri("order.xml")` raises `XPTY0004`. Call `doc` first.

## Conformance

- **W3C QT4 test suite** (`fn-document-uri`): 54 passed, 0 failed, 0 errors, 1 not run

## See also

[fn:base-uri](/reference/fn/base-uri), [fn:doc](/reference/fn/doc), [fn:root](/reference/fn/root)
