---
title: array:trunk
outline: [2, 3]
---

# array:trunk

<span class="ref-badge ref-complete">Complete</span>

Returns an array of all members but the last.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-trunk)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:trunk($array as array(*)) as array(*)
```

## When to use it

The counterpart of `array:foot`, as `array:tail` is of `array:head`: use it to process an array from the end, or to drop a trailing member such as an empty last line.

## Examples

```xquery
array:trunk([5, 6, 7]), array:trunk([5])
```

sxml prints:

```text
[5,6]
[]
```

### The empty array has no trunk

```xquery
array:trunk([])
```

raises `err:FOAY0001`.

## Conformance

- **W3C QT4 test suite** (`array-trunk`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[array:foot](/reference/array/foot), [array:tail](/reference/array/tail), [array:remove](/reference/array/remove), [fn:trunk](/reference/fn/trunk)
