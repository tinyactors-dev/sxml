---
title: fn:foot
outline: [2, 3]
---

# fn:foot

<span class="ref-badge ref-complete">Complete</span>

Returns the last item of a sequence, or `()` when the sequence is empty.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-foot)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:foot($input as item()*) as item()?
```

## When to use it

It is the same as `$input[last()]`, written as a function, and the counterpart of `head`. `trunk` gives everything but the last item.

## Examples

```xquery
foot(("a", "b", "c"))
```

sxml prints:

```text
"c"
```

### The last step of a path

```xquery
foot(tokenize("orders/2026/11/invoice.xml", "/"))
```

sxml prints:

```text
"invoice.xml"
```

### The empty sequence gives the empty sequence

```xquery
foot(())
```

sxml prints:

```text

```

## Notes

- An array is one item, so `foot([1, 2])` returns the whole array; use `array:foot` for its last member.

## Conformance

- **W3C QT4 test suite** (`fn-foot`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:trunk](/reference/fn/trunk), [fn:head](/reference/fn/head), [fn:tail](/reference/fn/tail), [array:foot](/reference/array/foot)
