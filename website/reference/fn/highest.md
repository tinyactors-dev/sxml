---
title: fn:highest
outline: [2, 3]
---

# fn:highest

<span class="ref-badge ref-complete">Complete</span>

Returns the items of a sequence whose key is the largest; all of them when several tie. The key is the item's atomized value unless you give a key function.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-highest)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:highest(
  $input as item()*,
  $collation as xs:string? := fn:default-collation(),
  $key as (fn($item as item()) as xs:anyAtomicType*)? := fn:data#1
) as item()*
```

## When to use it

Where `max` returns the largest value, `highest` returns the items that have it: the order with the largest total, the longest name. Pass `()` as the collation to keep the default and give a key as the third argument.

## Examples

### Ties are all returned

```xquery
highest((3, 10, 2, 10))
```

sxml prints:

```text
10
10
```

### The longest word

```xquery
highest(("apple", "fig", "kiwi"), (), string-length#1)
```

sxml prints:

```text
"apple"
```

### The most expensive product, not its price

With this document as the context item:

```xml
<products><p name="pen" price="2"/><p name="desk" price="140"/><p name="lamp" price="35"/></products>
```

```xquery
highest(/products/p, (), fn($p) { $p/@price }) ! string(@name)
```

sxml prints:

```text
"desk"
```

## Notes

- Untyped keys, such as attribute values, are compared as numbers, as in `max`; `sort` compares them as strings. So the key `$p/@price` above finds 140, not "35", but an untyped key that is not a number raises `FORG0001`: give a key function that returns a string when you mean text.

## Conformance

- **W3C QT4 test suite** (`fn-highest`): 36 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 1 not run here

## See also

[fn:lowest](/reference/fn/lowest), [fn:max](/reference/fn/max), [fn:sort](/reference/fn/sort)
