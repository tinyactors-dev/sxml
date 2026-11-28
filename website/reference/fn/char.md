---
title: fn:char
outline: [2, 3]
---

# fn:char

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a string containing a particular character or glyph.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-char)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-char)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:char($value as (xs:string | xs:integer)) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-char`): 48 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here
- **Declared type:** parameter $value: the specification declares (xs:string | xs:integer), sxml (xs:string | xs:positiveInteger)
