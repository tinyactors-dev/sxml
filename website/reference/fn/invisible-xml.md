---
title: fn:invisible-xml
outline: [2, 3]
---

# fn:invisible-xml

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Creates an Invisible XML parser for a grammar.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-invisible-xml)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on Invisible XML](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-invisible-xml)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:invisible-xml(
  $grammar as (xs:string | element(Q{}ixml))? := (),
  $options as map(*)? := {}
) as fn($input as xs:string) as item()
```

## Conformance

- **W3C QT4 test suite** (`fn-invisible-xml`): 16 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here
