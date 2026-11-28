---
title: fn:trunk
outline: [2, 3]
---

# fn:trunk

<span class="ref-badge ref-complete">Complete</span>

Returns every item of a sequence except the last; `()` when the sequence has one item or none.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-trunk)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:trunk($input as item()*) as item()*
```

## When to use it

The counterpart of `tail` at the other end: `trunk` and `foot` together are the whole sequence, as `head` and `tail` are.

## Examples

```xquery
trunk(("a", "b", "c"))
```

sxml prints:

```text
"a"
"b"
```

### The folder part of a path

```xquery
string-join(trunk(tokenize("orders/2026/invoice.xml", "/")), "/")
```

sxml prints:

```text
"orders/2026"
```

### Short sequences give the empty sequence

```xquery
trunk("a"), trunk(())
```

sxml prints:

```text

```

## Conformance

- **W3C QT4 test suite** (`fn-trunk`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:foot](/reference/fn/foot), [fn:tail](/reference/fn/tail), [fn:head](/reference/fn/head), [array:trunk](/reference/array/trunk)
