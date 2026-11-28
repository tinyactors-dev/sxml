---
title: fn:index-where
outline: [2, 3]
---

# fn:index-where

<span class="ref-badge ref-complete">Complete</span>

Returns the positions of the items of a sequence for which a predicate is true, in ascending order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-index-where)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:index-where(
  $input as item()*,
  $predicate as fn($item as item(), $pos as xs:integer) as xs:boolean?
) as xs:integer*
```

## When to use it

Use it where `index-of` would need a value but you have a condition: the position of the first blank line, of every item over a limit. `head(index-where(...))` finds the first one.

## Examples

```xquery
index-where((5, 8, 2, 9), fn($x) { $x gt 4 })
```

sxml prints:

```text
1
2
4
```

### Where the body of a message starts

With `$lines` bound to:

```xquery
("Subject: hi", "From: ada", "", "body")
```

```xquery
subsequence($lines, head(index-where($lines, fn($line) { $line eq "" })) + 1)
```

sxml prints:

```text
"body"
```

### No match, no positions

```xquery
index-where(("a", "b"), fn($x) { $x eq "z" })
```

sxml prints:

```text

```

## Conformance

- **W3C QT4 test suite** (`fn-index-where`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:index-of](/reference/fn/index-of), [fn:filter](/reference/fn/filter), [fn:items-at](/reference/fn/items-at), [fn:take-while](/reference/fn/take-while)
