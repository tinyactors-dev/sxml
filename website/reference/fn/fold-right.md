---
title: fn:fold-right
outline: [2, 3]
---

# fn:fold-right

<span class="ref-badge ref-complete">Complete</span>

Combines the items of a sequence from right to left: starting from an initial value, it calls a function with each item, last first, and the result so far, and returns the last result.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-fold-right)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:fold-right(
  $input as item()*,
  $init as item()*,
  $action as fn($item as item(), $acc as item()*) as item()*
) as item()*
```

## When to use it

Use it when the operation groups from the right, as nesting does: wrapping items one inside the next, or building a list back to front. For most other work `fold-left` is the natural choice.

## Examples

### The grouping is from the right

```xquery
fold-right((1, 2, 3), "0", fn($x, $acc) { "(" || $x || "+" || $acc || ")" })
```

sxml prints:

```text
"(1+(2+(3+0)))"
```

### Nesting elements, the first outermost

```xquery
fold-right(("order", "line", "price"), (), fn($name, $inner) { element { $name } { $inner } })
```

sxml prints:

```text
<order><line><price/></line></order>
```

## Notes

- The function takes the item first and the accumulator second, the reverse of `fold-left`.

## Conformance

- **W3C QT4 test suite** (`fn-fold-right`): 29 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:fold-left](/reference/fn/fold-left), [fn:scan](/reference/fn/scan), [fn:reverse](/reference/fn/reverse)
