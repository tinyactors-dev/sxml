---
title: fn:exactly-one
outline: [2, 3]
---

# fn:exactly-one

<span class="ref-badge ref-complete">Complete</span>

Returns its argument if it is exactly one item, and raises `FORG0005` if it is empty or has more than one.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Asserting cardinality](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-exactly-one)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:exactly-one($input as item()*) as item()
```

## When to use it

Use it to state an assumption about the data, so that a document that breaks it fails with a clear error at that point instead of giving a wrong answer later: `exactly-one(/order/customer)`. It also tells a static type checker that the value is a single item.

## Examples

```xquery
exactly-one("A1")
```

sxml prints:

```text
"A1"
```

### Asserting a single element

With this document as the context item:

```xml
<order><customer>ada</customer></order>
```

```xquery
string(exactly-one(/order/customer))
```

sxml prints:

```text
"ada"
```

### None, or more than one, is an error

```xquery
exactly-one(())
```

raises `err:FORG0005`.

```xquery
exactly-one((1, 2))
```

raises `err:FORG0005`.

## Conformance

- **W3C QT4 test suite** (`fn-exactly-one`): 54 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:zero-or-one](/reference/fn/zero-or-one), [fn:one-or-more](/reference/fn/one-or-more), [fn:count](/reference/fn/count), [fn:error](/reference/fn/error)
