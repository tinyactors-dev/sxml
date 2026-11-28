---
title: fn:unordered
outline: [2, 3]
---

# fn:unordered

<span class="ref-badge ref-complete">Complete</span>

Returns the items of a sequence in an order the processor may choose, telling it that the order does not matter.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unordered)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:unordered($input as item()*) as item()*
```

## When to use it

A hint for optimizers, wrapped around an expression whose order the caller will not use, as in `count(unordered(//item))`. sxml returns its argument unchanged, items in their original order.

## Examples

```xquery
unordered((3, 1, 2))
```

sxml prints:

```text
3
1
2
```

### Where the order cannot matter

With this document as the context item:

```xml
<order><item price="3"/><item price="4"/></order>
```

```xquery
sum(unordered(/order/item/@price))
```

sxml prints:

```text
7.0e0
```

## Notes

- Do not rely on the order of the result: another processor may return the items in any order.

## Conformance

- **W3C QT4 test suite** (`fn-unordered`): 43 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[fn:sort](/reference/fn/sort), [fn:reverse](/reference/fn/reverse)
