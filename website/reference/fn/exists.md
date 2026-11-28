---
title: fn:exists
outline: [2, 3]
---

# fn:exists

<span class="ref-badge ref-complete">Complete</span>

Tells whether a sequence has at least one item: the opposite of `empty`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-exists)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:exists($input as item()*) as xs:boolean
```

## When to use it

Use it when a condition means "is there one?", such as `exists(@id)`. Unlike `boolean`, it does not look at the item itself, so `exists(0)` and `exists("")` are `true`, and it never raises an error for a sequence of several atomic values.

## Examples

### Any item counts, whatever its value

```xquery
exists(()), exists(""), exists(0), exists(false())
```

sxml prints:

```text
false()
true()
true()
true()
```

### Does an element have an attribute?

With this document as the context item:

```xml
<item sku="A1" price="3"/>
```

```xquery
exists(/item/@price), exists(/item/@discount)
```

sxml prints:

```text
true()
false()
```

### Unlike boolean, several atomic values are fine

```xquery
exists((1, 2))
```

sxml prints:

```text
true()
```

## Notes

- `boolean((1, 2))` raises `FORG0006`, but `exists((1, 2))` is `true`: write `exists` when you mean "not empty".

## Conformance

- **W3C QT4 test suite** (`fn-exists`): 59 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:empty](/reference/fn/empty), [fn:boolean](/reference/fn/boolean), [fn:count](/reference/fn/count)
