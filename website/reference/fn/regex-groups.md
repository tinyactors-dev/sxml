---
title: fn:regex-groups
outline: [2, 3]
---

# fn:regex-groups

<span class="ref-badge ref-complete">Complete</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the set of captured groups associated with a matching segment during evaluation of the xsl:analyze-string instruction.
>
> — the summary in [XSLT 4.0](https://qt4cg.org/specifications/xslt-40/Overview.html#func-regex-groups)

- **Specification:** [XSLT 4.0, Captured Groups](https://qt4cg.org/specifications/xslt-40/Overview.html#func-regex-groups)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XSLT

## Signature

```xquery
fn:regex-groups() as map((xs:integer | xs:string), fn:captured-group-record)
```

## Conformance

- **W3C XSLT 4.0 test suite** (`regex`): 65 passed, 0 failed, 0 errors, 4 not run
- **Declared type:** result: the specification declares map((xs:integer | xs:string), fn:captured-group-record), sxml map(*)
