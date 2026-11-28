---
title: fn:remove
outline: [2, 3]
---

# fn:remove

<span class="ref-badge ref-complete">Complete</span>

Returns a sequence without the items at the given positions; positions out of range are ignored.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-remove)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:remove($input as item()*, $positions as xs:integer*) as item()*
```

## When to use it

Use it to drop items by position. To drop items by value, use a filter (`$input[. ne "x"]`) or `except` for nodes; to drop a run at either end, `tail`, `trunk` or `subsequence`.

## Examples

```xquery
remove(("a", "b", "c"), 2)
```

sxml prints:

```text
"a"
"c"
```

### Several positions at once

```xquery
remove(("a", "b", "c", "d"), (1, 3))
```

sxml prints:

```text
"b"
"d"
```

### Positions that do not exist change nothing

```xquery
remove(("a", "b"), (0, 9))
```

sxml prints:

```text
"a"
"b"
```

## Conformance

- **W3C QT4 test suite** (`fn-remove`): 62 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:insert-before](/reference/fn/insert-before), [fn:items-at](/reference/fn/items-at), [fn:tail](/reference/fn/tail), [fn:subsequence](/reference/fn/subsequence), [array:remove](/reference/array/remove)
