---
title: fn:count
outline: [2, 3]
---

# fn:count

<span class="ref-badge ref-complete">Complete</span>

Returns the number of items in a sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-count)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:count($input as item()*) as xs:integer
```

## When to use it

Use it for "how many": the lines of an order, the matches of a path. To test for none or some, `empty` and `exists` say it more directly than `count($x) = 0`.

## Examples

With this document as the context item:

```xml
<order><line/><line/><line/></order>
```

```xquery
count(/order/line)
```

sxml prints:

```text
3
```

### Sequences are flat; an array is one item

```xquery
count((1, (), (2, 3))), count([1, 2, 3])
```

sxml prints:

```text
3
1
```

### Counting distinct values

```xquery
count(distinct-values(("a", "b", "a")))
```

sxml prints:

```text
2
```

## Notes

- For the members of an array use `array:size`, for the entries of a map `map:size`; for characters in a string, `string-length`.

## Conformance

- **W3C QT4 test suite** (`fn-count`): 316 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:empty](/reference/fn/empty), [fn:exists](/reference/fn/exists), [array:size](/reference/array/size), [map:size](/reference/map/size), [fn:string-length](/reference/fn/string-length)
