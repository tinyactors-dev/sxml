---
title: fn:lowest
outline: [2, 3]
---

# fn:lowest

<span class="ref-badge ref-complete">Complete</span>

Returns the items of a sequence whose key is the smallest; all of them when several tie. The key is the item's atomized value unless you give a key function.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-lowest)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:lowest(
  $input as item()*,
  $collation as xs:string? := fn:default-collation(),
  $key as (fn($item as item()) as xs:anyAtomicType*)? := fn:data#1
) as item()*
```

## When to use it

Where `min` returns the smallest value, `lowest` returns the items that have it: the cheapest offer, the earliest booking. Pass `()` as the collation to keep the default and give a key as the third argument.

## Examples

```xquery
lowest((3, 1, 2, 1))
```

sxml prints:

```text
1
1
```

### The shortest word

```xquery
lowest(("apple", "fig", "kiwi"), (), string-length#1)
```

sxml prints:

```text
"fig"
```

### The earliest booking

With this document as the context item:

```xml
<bookings><b id="1" date="2026-03-01"/><b id="2" date="2026-01-15"/></bookings>
```

```xquery
lowest(/bookings/b, (), fn($b) { xs:date($b/@date) }) ! string(@id)
```

sxml prints:

```text
"2"
```

### The empty sequence gives the empty sequence

```xquery
lowest(())
```

sxml prints:

```text

```

## Notes

- Untyped keys are compared as numbers, as in `min`, so an untyped key that is not a number, such as a date in an attribute, raises `FORG0001`: cast it in the key function, as above.

## Conformance

- **W3C QT4 test suite** (`fn-lowest`): 36 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 1 not run here

## See also

[fn:highest](/reference/fn/highest), [fn:min](/reference/fn/min), [fn:sort](/reference/fn/sort)
