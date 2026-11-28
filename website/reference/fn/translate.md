---
title: fn:translate
outline: [2, 3]
---

# fn:translate

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `$value` modified by replacing or removing individual characters.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-translate)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-translate)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:translate(
  $value as xs:string?,
  $replace as xs:string,
  $with as xs:string
) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-translate`): 44 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here
