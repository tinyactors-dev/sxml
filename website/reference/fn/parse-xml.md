---
title: fn:parse-xml
outline: [2, 3]
---

# fn:parse-xml

<span class="ref-badge ref-complete">Complete</span>

Parses a string (or bytes) holding a complete XML document and returns a new document node, which you can navigate like any input document.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on XML Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-xml)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-xml(
  $value as (xs:string | xs:hexBinary | xs:base64Binary)?,
  $options as map(*)? := {}
) as document-node(*)?
```

## When to use it

Use it when XML arrives as text: a JSON field, a database column, an escaped payload inside another document. The text must be a whole well-formed document with exactly one root element; for a mix of elements and text use `parse-xml-fragment`, and for HTML `parse-html`.

## Examples

### Navigating the parsed document

```xquery
parse-xml('<order id="7"><item/><item/></order>')/order/@id/string()
```

sxml prints:

```text
"7"
```

### Unescaping an embedded payload

With this document as the context item:

```xml
<message><body>&lt;order total="12.50"/&gt;</body></message>
```

```xquery
parse-xml(/message/body)/order/@total/string()
```

sxml prints:

```text
"12.50"
```

### Whitespace stripped on request

```xquery
parse-xml("<order> <item/> </order>", { "strip-space": "all" })
```

sxml prints:

```text
<order><item/></order>
```

### Two root elements are not a document

```xquery
parse-xml("<item/><item/>")
```

raises `err:FODC0006`.

## Notes

- Each call makes a new tree: `parse-xml("<a/>") is parse-xml("<a/>")` is `false`. The document's base URI is the query's static base URI unless the `base-uri` option gives one.
- The empty sequence gives the empty sequence. An internal DTD subset is read, so entities it declares are expanded.

## Conformance

- **W3C QT4 test suite** (`fn-parse-xml`): 54 passed, 0 failed, 0 errors, 3 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here
- **Declared type:** parameter $value: the specification declares (xs:string | xs:hexBinary | xs:base64Binary)?, sxml xs:anyAtomicType?

## See also

[fn:parse-xml-fragment](/reference/fn/parse-xml-fragment), [fn:serialize](/reference/fn/serialize), [fn:parse-html](/reference/fn/parse-html), [fn:doc](/reference/fn/doc)
