---
title: fn:tokenize
outline: [2, 3]
---

# fn:tokenize

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a sequence of strings constructed by splitting the input wherever a separator is found; the separator is any substring that matches a given regular expression.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-tokenize)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions using regular expressions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-tokenize)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:tokenize(
  $value as xs:string?,
  $pattern as xs:string? := (),
  $flags as xs:string? := ""
) as xs:string*
```

## Conformance

- **W3C QT4 test suite** (`fn-tokenize`): 73 passed, 0 failed, 0 errors, 6 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here
