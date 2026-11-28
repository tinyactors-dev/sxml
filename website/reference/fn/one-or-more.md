---
title: fn:one-or-more
outline: [2, 3]
---

# fn:one-or-more

<span class="ref-badge ref-complete">Complete</span>

Returns its argument if it has at least one item, and raises `FORG0004` if it is the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Asserting cardinality](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-one-or-more)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:one-or-more($input as item()*) as item()+
```

## When to use it

Use it to assert that something required is present, such as the lines of an order, so that a missing part fails loudly where it is read.

## Examples

```xquery
one-or-more((1, 2))
```

sxml prints:

```text
1
2
```

### An order must have lines

With this document as the context item:

```xml
<order><line qty="2"/><line qty="1"/></order>
```

```xquery
sum(one-or-more(/order/line/@qty))
```

sxml prints:

```text
3.0e0
```

### The empty sequence is an error

```xquery
one-or-more(())
```

raises `err:FORG0004`.

## Conformance

- **W3C QT4 test suite** (`fn-one-or-more`): 56 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:exactly-one](/reference/fn/exactly-one), [fn:zero-or-one](/reference/fn/zero-or-one), [fn:exists](/reference/fn/exists)
