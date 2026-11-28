---
title: array:split
outline: [2, 3]
---

# array:split

<span class="ref-badge ref-complete">Complete</span>

Turns an array into a sequence of single-member arrays, one for each member, so members that are sequences stay apart.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-split)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:split($array as array(*)) as array(*)*
```

## When to use it

Use it to iterate over members with path or `for` expressions: `for $m in array:split($a) return ...` where `$m?*` is the member. `array:join` puts the pieces back together.

## Examples

```xquery
array:split([1, (2, 3), ()])
```

sxml prints:

```text
[1]
[(2,3)]
[()]
```

### A sum for each member

```xquery
array:split([ (1, 1), (2, 4), (3, 9) ]) ! sum(?*)
```

sxml prints:

```text
2
6
12
```

### Split and join are inverses

```xquery
array:join(array:split([1, (2, 3)]))
```

sxml prints:

```text
[1,(2,3)]
```

## Notes

- The empty array gives the empty sequence, not `[]`.

## Conformance

- **W3C QT4 test suite** (`array-split`): 11 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[array:join](/reference/array/join), [array:members](/reference/array/members), [array:items](/reference/array/items)
