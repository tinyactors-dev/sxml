---
title: array:reverse
outline: [2, 3]
---

# array:reverse

<span class="ref-badge ref-complete">Complete</span>

Returns an array with the same members in reverse order. Each member keeps its own items in their order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-reverse)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:reverse($array as array(*)) as array(*)
```

## When to use it

Note the difference from `fn:reverse`, which on an array does nothing: an array is one item, so `reverse([1, 2])` is `[1, 2]`.

## Examples

```xquery
array:reverse([1, (2, 3), 4])
```

sxml prints:

```text
[4,(2,3),1]
```

### fn:reverse sees one item

```xquery
reverse([1, 2]), array:reverse([1, 2])
```

sxml prints:

```text
[1,2]
[2,1]
```

## Conformance

- **W3C QT4 test suite** (`array-reverse`): 19 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:reverse](/reference/fn/reverse), [array:sort](/reference/array/sort), [array:slice](/reference/array/slice)
