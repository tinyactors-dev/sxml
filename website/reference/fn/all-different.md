---
title: fn:all-different
outline: [2, 3]
---

# fn:all-different

<span class="ref-badge ref-complete">Complete</span>

Tells whether no two atomic values of a sequence are equal; `true` for the empty sequence and for one value.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-all-different)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:all-different(
  $values as xs:anyAtomicType*,
  $collation as xs:string? := fn:default-collation()
) as xs:boolean
```

## When to use it

The check for unique keys: ids, order numbers, email addresses. When it fails, `duplicate-values` tells you which values repeat.

## Examples

```xquery
all-different((1, 2, 3)), all-different((1, 2, 1.0))
```

sxml prints:

```text
true()
false()
```

### Are the ids unique?

With this document as the context item:

```xml
<items><item id="A1"/><item id="B2"/><item id="A1"/></items>
```

```xquery
all-different(//item/@id), duplicate-values(//item/@id) ! string()
```

sxml prints:

```text
false()
"A1"
```

### A string and a number are different values

```xquery
all-different((1, "1"))
```

sxml prints:

```text
true()
```

## Conformance

- **W3C QT4 test suite** (`fn-all-different`): 35 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 2 not run here

## See also

[fn:all-equal](/reference/fn/all-equal), [fn:duplicate-values](/reference/fn/duplicate-values), [fn:distinct-values](/reference/fn/distinct-values)
