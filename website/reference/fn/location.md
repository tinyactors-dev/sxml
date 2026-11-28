---
title: fn:location
outline: [2, 3]
---

# fn:location

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns information about the location of the lexical representation of a node within the XML source document from which it was derived, if the information is available.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-location)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-location)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:location($node as xnode()? := .) as fn:location-record?
```

## Conformance

- **W3C QT4 test suite** (`fn-location`): 5 passed, 0 failed, 0 errors, 0 not run
