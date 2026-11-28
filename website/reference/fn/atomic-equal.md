---
title: fn:atomic-equal
outline: [2, 3]
---

# fn:atomic-equal

<span class="ref-badge ref-complete">Complete</span>

Tells whether two atomic values are the same value, by the rules maps use for their keys: any two values can be compared, `NaN` equals itself, and the answer never depends on a collation or timezone.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-atomic-equal)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:atomic-equal($value1 as xs:anyAtomicType, $value2 as xs:anyAtomicType) as xs:boolean
```

## When to use it

Use it where `eq` would raise an error for values of different types or give a context-dependent answer: comparing keys, values read from JSON, or values of unknown type. Strings are compared by codepoint, numbers by their mathematical value whatever their type.

## Examples

### Numbers by value, strings and numbers never equal

```xquery
atomic-equal(1, 1.0), atomic-equal(1, "1")
```

sxml prints:

```text
true()
false()
```

### No error where eq raises one

```xquery
1 eq "1"
```

raises `err:XPTY0004`.

### NaN equals itself

```xquery
atomic-equal(xs:double("NaN"), xs:double("NaN")), xs:double("NaN") eq xs:double("NaN")
```

sxml prints:

```text
true()
false()
```

### A value with a timezone never equals one without

```xquery
atomic-equal(xs:date("2026-01-01"), xs:date("2026-01-01Z"))
```

sxml prints:

```text
false()
```

## Notes

- Each argument must be exactly one atomic value: the empty sequence raises `XPTY0004`.
- Nodes are atomized to `xs:untypedAtomic`, which compares as a string: `atomic-equal(<a>1</a>, "1")` is `true`, `atomic-equal(<a>1</a>, 1)` is `false`. Cast the node's value first to compare it as a number.

## Conformance

- **W3C QT4 test suite** (`fn-atomic-equal`): 30 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 16 passed, 0 failed, 0 not run here

## See also

[fn:deep-equal](/reference/fn/deep-equal), [fn:compare](/reference/fn/compare), [fn:codepoint-equal](/reference/fn/codepoint-equal), [fn:distinct-values](/reference/fn/distinct-values)
