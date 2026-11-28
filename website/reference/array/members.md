---
title: array:members
outline: [2, 3]
---

# array:members

<span class="ref-badge ref-complete">Complete</span>

Returns the members of an array as a sequence of JNodes, one per member: `jvalue()` gives the member's value, a sequence kept whole, and `jkey()` its position.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-members)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:members($array as array(*)) as jnode()*
```

## When to use it

Use it to process members as separate items with ordinary sequence operations, then rebuild an array with `array:of-members`. When you only need the values, `array:split` (single-member arrays) or `$array?*` (flat items) may be simpler.

## Examples

### Values and positions

```xquery
array:members(["a", "b"]) ! (jkey() || "=" || jvalue())
```

sxml prints:

```text
"1=a"
"2=b"
```

### Each member stays whole

```xquery
array:members([ (1, 1), (2, 4), (3, 9) ]) ! sum(jvalue())
```

sxml prints:

```text
2
6
12
```

### A round trip

```xquery
array:of-members(array:members([1, (2, 3), ()]))
```

sxml prints:

```text
[1,(2,3),()]
```

## Notes

- The items are JNodes, not maps or arrays: read a member's value with `jvalue()`.

## Conformance

- **W3C QT4 test suite** (`array-members`): 7 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[array:of-members](/reference/array/of-members), [array:split](/reference/array/split), [array:items](/reference/array/items)
