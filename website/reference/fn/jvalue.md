---
title: fn:jvalue
outline: [2, 3]
---

# fn:jvalue

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns the ·jvalue· property of a JNode; any other item is returned unchanged.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-jvalue)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JNodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-jvalue)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:jvalue($input as item()? := .) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-jvalue`): 16 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 1 failed, 0 not run here
- **Declared type:** parameter $input: the specification declares item()?, sxml jnode()?

::: details The specification's examples that fail
```xquery
let $data := { "a": 1, "b": [ 2, 3 ] }
return ($data/a, $data?b?*, $data/b/*) ! jvalue()
```

The specification expects:

```text
1, 2, 3, 2, 3
```

sxml gives:

```text
ERROR http://www.w3.org/2005/xqt-errors XPTY0004 The value does not match the required type (XPath 4.0, section 3.4, coercion rules)
```

:::
