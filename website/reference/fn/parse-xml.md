---
title: fn:parse-xml
outline: [2, 3]
---

# fn:parse-xml

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> This function takes as input an XML document, and returns the document node at the root of an XDM tree representing the parsed document.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-xml)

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

## Conformance

- **W3C QT4 test suite** (`fn-parse-xml`): 54 passed, 0 failed, 0 errors, 3 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here
- **Declared type:** parameter $value: the specification declares (xs:string | xs:hexBinary | xs:base64Binary)?, sxml xs:anyAtomicType?
