---
title: fn:every
outline: [2, 3]
---

# fn:every

<span class="ref-badge ref-complete">Complete</span>

Tells whether a condition holds for every item of a sequence; without a condition, whether every item is true by its effective boolean value. `true` for the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-every)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:every(
  $input as item()*,
  $predicate as (fn($item as item(), $pos as xs:integer) as xs:boolean?)? := fn:boolean#1
) as xs:boolean
```

## When to use it

The function form of `every $x in ... satisfies ...`, handy in a pipeline or with a named predicate. The predicate may also take the item's position as a second argument.

## Examples

```xquery
every((1, 3, 5), fn($x) { $x mod 2 = 1 })
```

sxml prints:

```text
true()
```

### Is every line paid?

With this document as the context item:

```xml
<order><line status="paid"/><line status="open"/></order>
```

```xquery
every(/order/line, fn($line) { $line/@status = "paid" })
```

sxml prints:

```text
false()
```

### Without a predicate, each item's boolean value

```xquery
every((1, "x", true())), every((1, "", 3))
```

sxml prints:

```text
true()
false()
```

## Notes

- `every(())` is `true`: an empty order has every line paid. Guard with `exists` where that would be wrong.

## Conformance

- **W3C QT4 test suite** (`fn-every`): 33 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here

## See also

[fn:some](/reference/fn/some), [fn:filter](/reference/fn/filter), [fn:all-equal](/reference/fn/all-equal), [fn:boolean](/reference/fn/boolean)
