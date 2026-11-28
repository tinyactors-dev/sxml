---
title: fn:matches
outline: [2, 3]
---

# fn:matches

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns `true` if the supplied string matches a given regular expression.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-matches)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions using regular expressions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-matches)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:matches(
  $value as xs:string?,
  $pattern as xs:string,
  $flags as xs:string? := ""
) as xs:boolean
```

## Conformance

- **W3C QT4 test suite** (`fn-matches`, `fn-matches.re`): 1283 passed, 0 failed, 0 errors, 40 not run
- **The specification's examples:** 11 passed, 0 failed, 0 not run here
