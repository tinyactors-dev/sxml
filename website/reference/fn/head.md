---
title: fn:head
outline: [2, 3]
---

# fn:head

<span class="ref-badge ref-complete">Complete</span>

Returns the first item of a sequence, or `()` when the sequence is empty.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-head)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:head($input as item()*) as item()?
```

## When to use it

It is the same as `$input[1]`, and reads better at the end of a longer expression or when passed as a function, as in `for-each($groups, head#1)`. Its counterpart for the rest of the sequence is `tail`; for the last item, `foot`.

## Examples

```xquery
head(("a", "b", "c"))
```

sxml prints:

```text
"a"
```

### The empty sequence gives the empty sequence

```xquery
head(())
```

sxml prints:

```text

```

### The first item of each group

```xquery
for-each(([1, 2], [3, 4]), fn($a) { head($a?*) })
```

sxml prints:

```text
1
3
```

## Notes

- An array is one item, so `head([1, 2])` returns the whole array; use `array:head` for its first member.

## Conformance

- **W3C QT4 test suite** (`fn-head`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:tail](/reference/fn/tail), [fn:foot](/reference/fn/foot), [fn:trunk](/reference/fn/trunk), [fn:items-at](/reference/fn/items-at), [array:head](/reference/array/head)
