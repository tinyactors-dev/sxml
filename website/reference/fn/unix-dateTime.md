---
title: fn:unix-dateTime
outline: [2, 3]
---

# fn:unix-dateTime

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Returns a dateTime value for a Unix time.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unix-dateTime)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Constructing a dateTime](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unix-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:unix-dateTime($value as xs:integer? := 0) as xs:dateTimeStamp
```

## Conformance

- **W3C QT4 test suite** (`fn-unix-dateTime`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 1 failed, 0 not run here
- **Declared type:** parameter $value: the specification declares xs:integer?, sxml xs:nonNegativeInteger?

::: details The specification's examples that fail
```xquery
unix-dateTime(-1000 * 60 * 60 * 24)
```

The specification expects:

```text
xs:dateTime('1969-12-31T00:00:00Z')
```

sxml gives:

```text
ERROR http://www.w3.org/2005/xqt-errors XPTY0004 The value does not match the required type (XPath 4.0, section 3.4, coercion rules)
```

:::
