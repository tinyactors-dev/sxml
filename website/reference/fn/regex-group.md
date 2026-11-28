---
title: fn:regex-group
outline: [2, 3]
---

# fn:regex-group

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the string captured by a capturing subexpression of the regular expression used during evaluation of the xsl:analyze-string instruction.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-regex-group)

- **Specification:** [XSLT 4.0, Captured Groups](https://qt4cg.org/specifications/xslt-40/Overview.html#func-regex-group)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:regex-group($group as (xs:integer | xs:string)) as xs:string
```

## Conformance

- **W3C XSLT 4.0 test suite** (`regex`): 65 passed, 0 failed, 0 errors, 4 not run
