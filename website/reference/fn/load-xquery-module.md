---
title: fn:load-xquery-module
outline: [2, 3]
---

# fn:load-xquery-module

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Provides access to the public functions and global variables of a dynamically loaded XQuery library module.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-load-xquery-module)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Dynamic evaluation](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-load-xquery-module)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:load-xquery-module($module-uri as xs:string, $options as map(*)? := {}) as fn:load-xquery-module-record
```

## Conformance

- **W3C QT4 test suite** (`fn-load-xquery-module`): 125 passed, 0 failed, 0 errors, 16 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here
