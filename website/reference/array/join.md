---
title: array:join
outline: [2, 3]
---

# array:join

<span class="ref-badge ref-complete">Complete</span>

Concatenates a sequence of arrays into one array whose members are all their members, in order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-join)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:join($arrays as array(*)*) as array(*)
```

## When to use it

The array counterpart of sequence concatenation: use it to add several members at once, or to put back arrays made by `array:split`.

## Examples

```xquery
array:join(([1, 2], [3], []))
```

sxml prints:

```text
[1,2,3]
```

### No arrays give the empty array

```xquery
array:join(())
```

sxml prints:

```text
[]
```

### Nested arrays are not joined

```xquery
array:join(([[1]], [[2]]))
```

sxml prints:

```text
[[1],[2]]
```

## Conformance

- **W3C QT4 test suite** (`array-join`): 11 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[array:append](/reference/array/append), [array:split](/reference/array/split), [array:flatten](/reference/array/flatten)
