---
title: fn:parse-html
outline: [2, 3]
---

# fn:parse-html

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> This function takes as input an HTML document, and returns the document node at the root of an XDM tree representing the parsed document.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-html)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on HTML Data](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-html)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-html(
  $value as (xs:string | xs:hexBinary | xs:base64Binary)?,
  $options as map(*)? := {}
) as document-node(*:html)?
```

## Conformance

- **W3C QT4 test suite** (`fn-parse-html`): 22 passed, 0 failed, 0 errors, 0 not run
