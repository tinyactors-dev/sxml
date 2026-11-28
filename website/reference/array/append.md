---
title: array:append
outline: [2, 3]
---

# array:append

<span class="ref-badge ref-complete">Complete</span>

Returns a copy of an array with one new member added at the end. The new member may be any sequence, including the empty one.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-append)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:append($array as array(*), $member as item()*) as array(*)
```

## When to use it

Note that a sequence is added as one member: to add several members, join arrays with `array:join` instead.

## Examples

### A sequence becomes one member

```xquery
array:append([1, 2], (3, 4))
```

sxml prints:

```text
[1,2,(3,4)]
```

### Several members: join instead

```xquery
array:join(([1, 2], [3, 4]))
```

sxml prints:

```text
[1,2,3,4]
```

### Even the empty sequence is a member

```xquery
array:size(array:append([], ()))
```

sxml prints:

```text
1
```

## Conformance

- **W3C QT4 test suite** (`array-append`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[array:insert-before](/reference/array/insert-before), [array:join](/reference/array/join), [array:put](/reference/array/put), [map:put](/reference/map/put)
