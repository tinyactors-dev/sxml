---
title: fn:tail
outline: [2, 3]
---

# fn:tail

<span class="ref-badge ref-complete">Complete</span>

Returns every item of a sequence except the first; `()` when the sequence has one item or none.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-tail)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:tail($input as item()*) as item()*
```

## When to use it

The usual partner of `head` in a recursive function that takes a sequence apart one item at a time. For a plain loop, `fold-left` or `for-each` say the same without recursion.

## Examples

```xquery
tail(("a", "b", "c"))
```

sxml prints:

```text
"b"
"c"
```

### Skipping a header row

```xquery
tail(tokenize("sku,qty
A1,3
B2,4", "
"))
```

sxml prints:

```text
"A1,3"
"B2,4"
```

### Short sequences give the empty sequence

```xquery
tail("a"), tail(())
```

sxml prints:

```text

```

## Conformance

- **W3C QT4 test suite** (`fn-tail`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:head](/reference/fn/head), [fn:trunk](/reference/fn/trunk), [fn:foot](/reference/fn/foot), [fn:subsequence](/reference/fn/subsequence), [fn:remove](/reference/fn/remove)
