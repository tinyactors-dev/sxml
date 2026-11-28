---
title: array:of-members
outline: [2, 3]
---

# array:of-members

<span class="ref-badge ref-complete">Complete</span>

Builds an array from a sequence of JNodes, one member per JNode, each member the JNode's value. The inverse of `array:members`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-of-members)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:of-members($input as jnode()*) as array(*)
```

## When to use it

Use it to reassemble an array after taking it apart with `array:members`, or with `jtree()` to make members that are sequences. For plain items, `array:build` is simpler.

## Examples

### Members that are sequences

```xquery
array:of-members((1 to 3) ! jtree((., . * .)))
```

sxml prints:

```text
[(1,1),(2,4),(3,9)]
```

### Reordering members

```xquery
array:of-members(reverse(array:members([ (1, 2), 3 ])))
```

sxml prints:

```text
[3,(1,2)]
```

### Items that are not JNodes

```xquery
array:of-members((1, 2))
```

raises `err:XPTY0004`.

## Conformance

- **W3C QT4 test suite** (`array-of-members`): 6 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[array:members](/reference/array/members), [array:build](/reference/array/build), [array:join](/reference/array/join)
