---
title: array:foot
outline: [2, 3]
---

# array:foot

<span class="ref-badge ref-complete">Complete</span>

Returns the last member of an array, which may be a sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-foot)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:foot($array as array(*)) as item()*
```

## When to use it

Shorter than `$array(array:size($array))`. Its counterpart for the rest of the array is `array:trunk`.

## Examples

```xquery
array:foot([5, 6, 7, 8])
```

sxml prints:

```text
8
```

### A member that is a sequence

```xquery
array:foot([ ("a", "b"), ("c", "d") ])
```

sxml prints:

```text
"c"
"d"
```

### The empty array has no last member

```xquery
array:foot([])
```

raises `err:FOAY0001`.

## Conformance

- **W3C QT4 test suite** (`array-foot`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[array:head](/reference/array/head), [array:trunk](/reference/array/trunk), [array:get](/reference/array/get), [fn:foot](/reference/fn/foot)
