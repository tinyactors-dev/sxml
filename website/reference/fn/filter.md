---
title: fn:filter
outline: [2, 3]
---

# fn:filter

<span class="ref-badge ref-complete">Complete</span>

Returns the items of a sequence for which a predicate function returns `true`, in their original order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-filter)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:filter(
  $input as item()*,
  $predicate as fn($item as item(), $pos as xs:integer) as xs:boolean?
) as item()*
```

## When to use it

It does what a predicate `$input[...]` does, but takes the test as a function value, so the condition can be passed in, stored or chosen at run time. The predicate may also take the item's position as a second argument.

## Examples

```xquery
filter(1 to 10, fn($x) { $x mod 3 = 0 })
```

sxml prints:

```text
3
6
9
```

### A condition passed in as a value

```xquery
let $paid := fn($order) { $order?status = "paid" }
return filter(({ "status": "paid" }, { "status": "open" }), $paid)
```

sxml prints:

```text
{"status":"paid"}
```

### By position

```xquery
filter(("a", "b", "c"), fn($x, $pos) { $pos ne 2 })
```

sxml prints:

```text
"a"
"c"
```

### The predicate must return a boolean

```xquery
filter((1, 2), fn($x) { 1 })
```

raises `err:XPTY0004`.

## Notes

- Unlike a predicate in brackets, a number is not a position here and a non-boolean is not converted: return `true()` or `false()` (or `()`, which counts as false).
- A prefix consumer such as `head` can stop once enough items match when the input is a direct `generate` or `for-each` call.

## Conformance

- **W3C QT4 test suite** (`fn-filter`): 37 passed, 0 failed, 0 errors, 11 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:index-where](/reference/fn/index-where), [fn:take-while](/reference/fn/take-while), [fn:drop-while](/reference/fn/drop-while), [fn:some](/reference/fn/some), [fn:partition](/reference/fn/partition)
