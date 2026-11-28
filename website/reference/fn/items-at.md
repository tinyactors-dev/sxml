---
title: fn:items-at
outline: [2, 3]
---

# fn:items-at

<span class="ref-badge ref-complete">Complete</span>

Picks the items at the given positions, in the order the positions are listed; positions out of range are skipped.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-items-at)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:items-at($input as item()*, $at as xs:integer*) as item()*
```

## When to use it

Use it instead of a filter when the positions are not contiguous, should come out in another order, or repeat: `$input[(4, 1)]` returns the items in their original order, `items-at($input, (4, 1))` in the order asked.

## Examples

### The order of the positions is kept

```xquery
items-at(("a", "b", "c", "d"), (4, 1))
```

sxml prints:

```text
"d"
"a"
```

### Repeated and missing positions

```xquery
items-at(("a", "b", "c"), (2, 2, 9))
```

sxml prints:

```text
"b"
"b"
```

### Compared with a filter

```xquery
("a", "b", "c", "d")[(4, 1)]
```

sxml prints:

```text
"a"
"d"
```

## Conformance

- **W3C QT4 test suite** (`fn-items-at`): 30 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[fn:subsequence](/reference/fn/subsequence), [fn:slice](/reference/fn/slice), [fn:index-of](/reference/fn/index-of), [fn:index-where](/reference/fn/index-where), [fn:remove](/reference/fn/remove)
