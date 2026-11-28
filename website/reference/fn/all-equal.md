---
title: fn:all-equal
outline: [2, 3]
---

# fn:all-equal

<span class="ref-badge ref-complete">Complete</span>

Tells whether all the atomic values of a sequence are equal to one another; `true` for the empty sequence and for one value.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-all-equal)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:all-equal(
  $values as xs:anyAtomicType*,
  $collation as xs:string? := fn:default-collation()
) as xs:boolean
```

## When to use it

Use it to check that a set of records agree, such as all the lines of an order having the same currency. Values compare as in `distinct-values`, so strings and numbers are never equal and no error is raised.

## Examples

```xquery
all-equal((1, 1.0, 1e0)), all-equal(("a", "b"))
```

sxml prints:

```text
true()
false()
```

### Do all lines use one currency?

With this document as the context item:

```xml
<order><line currency="EUR"/><line currency="EUR"/></order>
```

```xquery
all-equal(/order/line/@currency)
```

sxml prints:

```text
true()
```

### With a collation

```xquery
all-equal(("paid", "PAID"), "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive")
```

sxml prints:

```text
true()
```

## Notes

- `all-equal(())` is `true`: guard with `exists` when an empty input should fail the check.

## Conformance

- **W3C QT4 test suite** (`fn-all-equal`): 35 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 2 not run here

## See also

[fn:all-different](/reference/fn/all-different), [fn:distinct-values](/reference/fn/distinct-values), [fn:atomic-equal](/reference/fn/atomic-equal)
