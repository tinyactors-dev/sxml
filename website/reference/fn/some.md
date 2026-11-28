---
title: fn:some
outline: [2, 3]
---

# fn:some

<span class="ref-badge ref-complete">Complete</span>

Tells whether a condition holds for at least one item of a sequence; without a condition, whether any item is true by its effective boolean value. `false` for the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-some)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:some(
  $input as item()*,
  $predicate as (fn($item as item(), $pos as xs:integer) as xs:boolean?)? := fn:boolean#1
) as xs:boolean
```

## When to use it

The function form of `some $x in ... satisfies ...`. The predicate may also take the item's position as a second argument.

## Examples

```xquery
some((1, 2, 3), fn($x) { $x gt 2 })
```

sxml prints:

```text
true()
```

### Is any line out of stock?

With this document as the context item:

```xml
<order><line stock="4"/><line stock="0"/></order>
```

```xquery
some(/order/line, fn($line) { $line/@stock = 0 })
```

sxml prints:

```text
true()
```

### Without a predicate, each item's boolean value

```xquery
some((0, "", false())), some((0, "", 1))
```

sxml prints:

```text
false()
true()
```

## Conformance

- **W3C QT4 test suite** (`fn-some`): 33 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here

## See also

[fn:every](/reference/fn/every), [fn:exists](/reference/fn/exists), [fn:filter](/reference/fn/filter), [fn:index-where](/reference/fn/index-where)
