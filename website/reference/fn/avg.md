---
title: fn:avg
outline: [2, 3]
---

# fn:avg

<span class="ref-badge ref-complete">Complete</span>

Returns the mean of a sequence of numbers or of durations; `()` for the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-avg)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:avg($values as xs:anyAtomicType*) as xs:anyAtomicType?
```

## When to use it

Values read from a document are untyped and are averaged as `xs:double`. Integers and decimals give an `xs:decimal`, durations a duration of the same kind.

## Examples

```xquery
avg((1, 2)), avg((1, 2, 4))
```

sxml prints:

```text
1.5
2.333333333333333333333333333333333
```

### The mean price of an order's lines

With this document as the context item:

```xml
<order><line price="3"/><line price="4"/></order>
```

```xquery
avg(/order/line/@price)
```

sxml prints:

```text
3.5e0
```

### Durations

```xquery
avg((xs:dayTimeDuration("PT1H"), xs:dayTimeDuration("PT2H")))
```

sxml prints:

```text
xs:dayTimeDuration("PT1H30M")
```

### Strings cannot be averaged

```xquery
avg(("a", "b"))
```

raises `err:FORG0006`.

## Notes

- The empty sequence gives `()`, not 0 or `NaN`: write `(avg($x), 0)[1]` when a number is needed.

## Conformance

- **W3C QT4 test suite** (`fn-avg`): 242 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:sum](/reference/fn/sum), [fn:count](/reference/fn/count), [fn:max](/reference/fn/max), [fn:min](/reference/fn/min)
