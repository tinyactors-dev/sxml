---
title: fn:zero-or-one
outline: [2, 3]
---

# fn:zero-or-one

<span class="ref-badge ref-complete">Complete</span>

Returns its argument if it has at most one item, and raises `FORG0003` if it has more.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Asserting cardinality](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-zero-or-one)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:zero-or-one($input as item()*) as item()?
```

## When to use it

Use it for optional values that must not repeat, such as an optional `discount` element: the call passes `()` and a single item through and fails on a second one, which would otherwise be silently ignored or cause an error far from its cause.

## Examples

```xquery
zero-or-one(()), zero-or-one("x")
```

sxml prints:

```text
"x"
```

### An optional element

With this document as the context item:

```xml
<order><discount>5</discount></order>
```

```xquery
number(zero-or-one(/order/discount))
```

sxml prints:

```text
5.0e0
```

### Two items are an error

```xquery
zero-or-one((1, 2))
```

raises `err:FORG0003`.

## Conformance

- **W3C QT4 test suite** (`fn-zero-or-one`): 51 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:exactly-one](/reference/fn/exactly-one), [fn:one-or-more](/reference/fn/one-or-more), [fn:head](/reference/fn/head)
