---
title: fn:parse-xml-fragment
outline: [2, 3]
---

# fn:parse-xml-fragment

<span class="ref-badge ref-complete">Complete</span>

Parses a string of XML content that need not be a whole document: any number of elements, text in between, or no element at all. Returns a document node whose children are the parsed nodes.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on XML Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-xml-fragment)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-xml-fragment(
  $value as (xs:string | xs:hexBinary | xs:base64Binary)?,
  $options as map(*)? := {}
) as document-node()?
```

## When to use it

Use it for mixed content stored as text, such as a rich-text field holding `<b>x</b> and <i>y</i>`, where `parse-xml` would refuse the missing single root.

## Examples

### Elements and text, no single root

```xquery
count(parse-xml-fragment("<b>x</b> and <i>y</i>")/node())
```

sxml prints:

```text
3
```

### Text alone is content too

```xquery
parse-xml-fragment("just text") instance of document-node()
```

sxml prints:

```text
true()
```

### Tags must still balance

```xquery
parse-xml-fragment("<b>bold")
```

raises `err:FODC0006`.

## Notes

- The fragment may start with a text declaration (`<?xml version="1.0" encoding="UTF-8"?>`) but not a DOCTYPE, and it may use only the predefined entities. The empty string gives an empty document node.

## Conformance

- **W3C QT4 test suite** (`fn-parse-xml-fragment`): 40 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 1 passed, 0 failed, 5 not run here
- **Declared type:** parameter $value: the specification declares (xs:string | xs:hexBinary | xs:base64Binary)?, sxml xs:anyAtomicType?

## See also

[fn:parse-xml](/reference/fn/parse-xml), [fn:serialize](/reference/fn/serialize), [fn:parse-html](/reference/fn/parse-html)
