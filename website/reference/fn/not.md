---
title: fn:not
outline: [2, 3]
---

# fn:not

<span class="ref-badge ref-complete">Complete</span>

Returns true when the effective boolean value of its argument is false, and false when it is true: the negation of `boolean()`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on Boolean values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-not)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:not($input as item()*) as xs:boolean
```

## When to use it

XPath has no negation operator, so this function is how a condition is negated: `item[not(@price)]` selects items without a price attribute. For "no item at all", `empty($items)` says the same as `not($items)` and reads better.

## Examples

### Selecting what lacks an attribute

With this document as the context item:

```xml
<order><item price="3"/><item/></order>
```

```xquery
count(//item[not(@price)])
```

sxml prints:

```text
1
```

### Negating the effective boolean value

```xquery
not(()), not(""), not(0), not("false")
```

sxml prints:

```text
true()
true()
true()
false()
```

```xquery
not((1, 2))
```

raises `err:FORG0006`.

## Notes

- `not($a = $b)` and `$a != $b` differ when either side is a sequence: `not((1, 2) = 1)` is false, but `(1, 2) != 1` is true, because `2` differs from `1`.

## Conformance

- **W3C QT4 test suite** (`fn-not`): 83 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[fn:boolean](/reference/fn/boolean), [fn:empty](/reference/fn/empty), [fn:exists](/reference/fn/exists), [fn:true](/reference/fn/true), [fn:false](/reference/fn/false)
