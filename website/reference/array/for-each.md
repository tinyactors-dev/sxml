---
title: array:for-each
outline: [2, 3]
---

# array:for-each

<span class="ref-badge ref-complete">Complete</span>

Returns a new array of the same size, each member replaced by the result of a function applied to it.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions that operate on arrays](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-array-for-each)
- **Namespace:** `http://www.w3.org/2005/xpath-functions/array`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
array:for-each(
  $array as array(*),
  $action as fn($member as item()*, $pos as xs:integer) as item()*
) as array(*)
```

## When to use it

The array version of `fn:for-each`: it keeps one member per input member, so a function returning a sequence (or nothing) still gives one member. To get a flat sequence instead, map over `$array?*`.

## Examples

```xquery
array:for-each([1, 2, 3], fn { . * 10 })
```

sxml prints:

```text
[10,20,30]
```

### Results stay one member each

```xquery
array:for-each(["a b", "c"], tokenize#1)
```

sxml prints:

```text
[("a","b"),"c"]
```

### The position as a second argument

```xquery
array:for-each(["pen", "ink"], fn($m, $pos) { $pos || ":" || $m })
```

sxml prints:

```text
["1:pen","2:ink"]
```

## Conformance

- **W3C QT4 test suite** (`array-for-each`): 12 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[array:for-each-pair](/reference/array/for-each-pair), [array:build](/reference/array/build), [array:filter](/reference/array/filter), [fn:for-each](/reference/fn/for-each), [map:for-each](/reference/map/for-each)
