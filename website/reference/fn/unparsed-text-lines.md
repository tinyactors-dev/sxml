---
title: fn:unparsed-text-lines
outline: [2, 3]
---

# fn:unparsed-text-lines

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> The `fn:unparsed-text-lines` function reads an external resource (for example, a file) and returns its contents as a sequence of strings, one for each line of text in the string representation of the resource.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unparsed-text-lines)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unparsed-text-lines)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:unparsed-text-lines(
  $source as xs:string?,
  $options as (xs:string | map(*))? := {}
) as xs:string*
```

## Conformance

- **W3C QT4 test suite** (`fn-unparsed-text-lines`): 58 passed, 0 failed, 0 errors, 6 not run
