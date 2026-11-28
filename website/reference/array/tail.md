---
title: array:tail
outline: [2, 3]
---

# array:tail

<span class="ref-badge ref-complete">Complete</span>

Returns an array of all members but the first.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-tail)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:tail($array as array(*)) as array(*)
```

## When to use it

With `array:head`, it takes an array apart from the front, as in recursive processing.

## Examples

```xquery
array:tail([5, 6, 7]), array:tail([5])
```

sxml prints:

```text
[6,7]
[]
```

### The empty array has no tail

```xquery
array:tail([])
```

raises `err:FOAY0001`.

## Notes

- Unlike `fn:tail`, which gives `()` for an empty sequence, this raises an error for an empty array.

## Conformance

- **W3C QT4 test suite** (`array-tail`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[array:head](/reference/array/head), [array:trunk](/reference/array/trunk), [array:remove](/reference/array/remove), [fn:tail](/reference/fn/tail)
