---
title: fn:duplicate-values
outline: [2, 3]
---

# fn:duplicate-values

<span class="ref-badge ref-complete">Complete</span>

Returns the atomic values that occur more than once in a sequence, each once, in the order of their second occurrence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-duplicate-values)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:duplicate-values(
  $values as xs:anyAtomicType*,
  $collation as xs:string? := fn:default-collation()
) as xs:anyAtomicType*
```

## When to use it

Use it to report what breaks a uniqueness rule, such as repeated ids or order numbers. For a yes/no answer, `all-different` is the test.

## Examples

```xquery
duplicate-values(("b", "a", "b", "c", "a", "b"))
```

sxml prints:

```text
"b"
"a"
```

### Repeated ids in a document

With this document as the context item:

```xml
<items><item id="A1"/><item id="B2"/><item id="A1"/></items>
```

```xquery
duplicate-values(//item/@id) ! string()
```

sxml prints:

```text
"A1"
```

### No duplicates, no result

```xquery
duplicate-values((1, 2, 3))
```

sxml prints:

```text

```

## Notes

- The value returned is the second occurrence, which matters when equal values differ in type: `duplicate-values((1, 2, 1.0))` returns the `xs:decimal` 1.0.

## Conformance

- **W3C QT4 test suite** (`fn-duplicate-values`): 127 passed, 1 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

::: details Test suite discrepancies

- `fn-duplicate-values/cbcl-duplicate-values-002c` (XQ40, fail). F&O 4.0 compares numbers by atomic-equal without numeric promotion. The fixture counts distinct binary representations of 333.3 as duplicates.

:::

## See also

[fn:distinct-values](/reference/fn/distinct-values), [fn:all-different](/reference/fn/all-different), [fn:index-of](/reference/fn/index-of)
