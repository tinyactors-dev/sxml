---
title: fn:replace
outline: [2, 3]
---

# fn:replace

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a string produced from the input string by replacing any segments that match a given regular expression with a supplied replacement string, provided either literally, or by invoking a supplied function.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-replace)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions using regular expressions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-replace)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:replace(
  $value as xs:string?,
  $pattern as xs:string,
  $replacement as (xs:string | fn($match as xs:untypedAtomic, $groups as map((xs:integer | xs:string), xs:untypedAtomic)) as item()?)? := "",
  $flags as xs:string? := ""
) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-replace`): 188 passed, 0 failed, 0 errors, 10 not run
- **The specification's examples:** 16 passed, 0 failed, 0 not run here
- **Signature differs:** arities: the specification has 2, 3, 4, sxml 3, 4
