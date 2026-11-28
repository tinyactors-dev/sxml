---
title: fn:partition
outline: [2, 3]
---

# fn:partition

<span class="ref-badge ref-complete">Complete</span>

Splits a sequence into consecutive groups, returned as arrays: a new group starts at each item for which a function, given the group so far and the item, returns `true`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-partition)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:partition(
  $input as item()*,
  $split-when as fn($partition as item()*, $item as item(), $pos as xs:integer) as xs:boolean?
) as array(item()*)*
```

## When to use it

Use it for groups of adjacent items: fixed-size batches, runs of consecutive numbers, the lines between blank lines. The function sees the current group, so it can decide by its size or its last item. For groups by a key regardless of position, use `group by` or `xsl:for-each-group`.

## Examples

### Batches of three

```xquery
partition(1 to 7, fn($group, $x) { count($group) eq 3 })
```

sxml prints:

```text
[1,2,3]
[4,5,6]
[7]
```

### Runs of consecutive numbers

```xquery
partition((1, 2, 4, 5, 6, 9), fn($group, $x) { $x ne foot($group) + 1 })
```

sxml prints:

```text
[1,2]
[4,5,6]
[9]
```

### Each array's members are one group

```xquery
partition(("a", "b", "c", "d"), fn($group, $x) { count($group) eq 2 }) ! string-join(?*)
```

sxml prints:

```text
"ab"
"cd"
```

## Notes

- The first item always starts the first group; the function is not called for it.

## Conformance

- **W3C QT4 test suite** (`fn-partition`): 25 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:scan](/reference/fn/scan), [fn:fold-left](/reference/fn/fold-left), [fn:filter](/reference/fn/filter)
