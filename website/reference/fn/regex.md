---
title: fn:regex
outline: [2, 3]
---

# fn:regex

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Processes a regular expression, plus flags, into a form suitable for repeated use.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-regex)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions using regular expressions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-regex)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:regex($pattern as xs:string, $flags as xs:string? := "") as fn:compiled-regex-record
```

## Conformance

- **W3C QT4 test suite** (`fn-regex`): 30 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here
