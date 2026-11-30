---
title: fn:for-each
outline: [2, 3]
---

# fn:for-each

<span class="ref-badge ref-complete">Complete</span>

Calls a function on each item of a sequence and returns all the results, in order, as one sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-for-each)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:for-each(
  $input as item()*,
  $action as fn($item as item(), $pos as xs:integer) as item()*
) as item()*
```

## When to use it

It is the function form of the simple map operator: `for-each($x, $f)` is `$x ! $f(.)`. Reach for it when the function is a value passed in, or when you want the item's position, which the function may take as a second argument.

## Examples

```xquery
for-each(1 to 3, fn($x) { $x * $x })
```

sxml prints:

```text
1
4
9
```

### A named function

```xquery
for-each(("paid", "open"), upper-case#1)
```

sxml prints:

```text
"PAID"
"OPEN"
```

### With the position

```xquery
for-each(("a", "b"), fn($x, $pos) { $pos || ":" || $x })
```

sxml prints:

```text
"1:a"
"2:b"
```

## Notes

- Results are concatenated: a function that returns two items for each input gives twice as many items, and one that returns `()` drops the item.
- A prefix consumer such as `head` or `subsequence` can pull results from a direct `for-each(generate(...), ...)` call as it needs them.

## Conformance

- **W3C QT4 test suite** (`fn-for-each`): 21 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:for-each-pair](/reference/fn/for-each-pair), [fn:filter](/reference/fn/filter), [fn:fold-left](/reference/fn/fold-left), [array:for-each](/reference/array/for-each)
