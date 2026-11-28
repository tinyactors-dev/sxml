---
title: array:head
outline: [2, 3]
---

# array:head

<span class="ref-badge ref-complete">Complete</span>

Returns the first member of an array, which may be a sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-head)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:head($array as array(*)) as item()*
```

## When to use it

Together with `array:tail` it takes an array apart from the front, as in recursive functions. It is the same as `$array(1)`.

## Examples

```xquery
array:head([5, 6, 7])
```

sxml prints:

```text
5
```

### The whole first member

```xquery
array:head([ (1, 2), 3 ])
```

sxml prints:

```text
1
2
```

### The empty array has no head

```xquery
array:head([])
```

raises `err:FOAY0001`.

## Notes

- Unlike `fn:head`, which gives `()` for an empty sequence, this raises an error for an empty array: test `array:empty` first.

## Conformance

- **W3C QT4 test suite** (`array-head`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[array:tail](/reference/array/tail), [array:foot](/reference/array/foot), [array:get](/reference/array/get), [fn:head](/reference/fn/head)
