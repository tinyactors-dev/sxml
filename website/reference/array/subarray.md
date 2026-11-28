---
title: array:subarray
outline: [2, 3]
---

# array:subarray

<span class="ref-badge ref-complete">Complete</span>

Returns the members from a start position, either to the end or for a given number of members. A range that runs outside the array, or a negative length, is an error.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-subarray)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:subarray(
  $array as array(*),
  $start as xs:integer,
  $length as xs:integer? := ()
) as array(*)
```

## When to use it

Use it when an out-of-range request is a bug you want reported. For forgiving selection, negative positions or steps, use `array:slice`.

## Examples

```xquery
array:subarray(["a", "b", "c", "d"], 2), array:subarray(["a", "b", "c", "d"], 2, 2)
```

sxml prints:

```text
["b","c","d"]
["b","c"]
```

### Starting just past the end gives the empty array

```xquery
array:subarray(["a", "b", "c", "d"], 5)
```

sxml prints:

```text
[]
```

### Asking for too many

```xquery
array:subarray(["a", "b", "c", "d"], 4, 2)
```

raises `err:FOAY0001`.

### A negative length

```xquery
array:subarray(["a", "b"], 1, -1)
```

raises `err:FOAY0002`.

## Conformance

- **W3C QT4 test suite** (`array-subarray`): 24 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[array:slice](/reference/array/slice), [array:head](/reference/array/head), [array:tail](/reference/array/tail), [fn:subsequence](/reference/fn/subsequence)
