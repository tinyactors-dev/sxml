---
title: fn:insert-before
outline: [2, 3]
---

# fn:insert-before

<span class="ref-badge ref-complete">Complete</span>

Returns a copy of a sequence with other items inserted before a given position; a position past the end appends them, one below 1 prepends them.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-insert-before)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:insert-before(
  $input as item()*,
  $position as xs:integer,
  $insert as item()*
) as item()*
```

## When to use it

Use it for an insertion at a computed position. To add at either end, the comma operator is shorter: `($first, $input)`, `($input, $last)`.

## Examples

```xquery
insert-before(("a", "b", "c"), 2, "x")
```

sxml prints:

```text
"a"
"x"
"b"
"c"
```

### Out-of-range positions clamp to the ends

```xquery
insert-before(("a", "b"), 0, "x"), insert-before(("a", "b"), 10, "y")
```

sxml prints:

```text
"x"
"a"
"b"
"a"
"b"
"y"
```

### Several items at once

```xquery
insert-before((1, 4), 2, (2, 3))
```

sxml prints:

```text
1
2
3
4
```

## Notes

- The input is not changed: sequences are values, and the function returns a new one.

## Conformance

- **W3C QT4 test suite** (`fn-insert-before`): 51 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:remove](/reference/fn/remove), [fn:insert-separator](/reference/fn/insert-separator), [fn:subsequence](/reference/fn/subsequence), [array:insert-before](/reference/array/insert-before)
