---
title: fn:type-of
outline: [2, 3]
---

# fn:type-of

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns information about the type of a value, as a string.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-type-of)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions returning type information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-type-of)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:type-of($value as item()*) as xs:string
```

## Conformance

- **W3C QT4 test suite** (`fn-type-of`): 35 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 13 passed, 1 failed, 0 not run here

::: details The specification's examples that fail
```xquery
type-of(parse-uri('http://example.com/'))
```

The specification expects:

```text
"Q{http://www.w3.org/2005/xpath-functions}uri-structure-record"
```

sxml gives:

```text
FAIL "map(*)" <> "Q{http://www.w3.org/2005/xpath-functions}uri-structure-record"
```

:::
