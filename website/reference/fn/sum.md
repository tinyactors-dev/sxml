---
title: fn:sum
outline: [2, 3]
---

# fn:sum

<span class="ref-badge ref-complete">Complete</span>

Adds up a sequence of numbers or of durations of one kind. The empty sequence gives 0, or the second argument when there is one.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Aggregate functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-sum)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:sum(
  $values as xs:anyAtomicType*,
  $zero as xs:anyAtomicType? := 0
) as xs:anyAtomicType?
```

## When to use it

Values read from a document are untyped and are added as `xs:double`. To add up durations, pass a zero duration as the second argument so that an empty input gives a duration, not the integer 0.

## Examples

```xquery
sum((1, 2, 3)), sum(())
```

sxml prints:

```text
6
0
```

### An order's total

With this document as the context item:

```xml
<order><line price="3"/><line price="4.5"/></order>
```

```xquery
sum(/order/line/@price)
```

sxml prints:

```text
7.5e0
```

### Durations, with a zero for the empty case

```xquery
sum((xs:dayTimeDuration("PT1H"), xs:dayTimeDuration("PT30M"))), sum((), xs:dayTimeDuration("PT0S"))
```

sxml prints:

```text
xs:dayTimeDuration("PT1H30M")
xs:dayTimeDuration("PT0S")
```

### Numbers and durations do not mix

```xquery
sum((1, xs:dayTimeDuration("PT1H")))
```

raises `err:FORG0006`.

## Notes

- `sum((), ())` is `()`: use that form when "no values" must stay distinguishable from a total of zero.
- To sum prices as exact decimals rather than doubles, cast them: `sum(/order/line/@price ! xs:decimal(.))`.

## Conformance

- **W3C QT4 test suite** (`fn-sum`): 229 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here

## See also

[fn:avg](/reference/fn/avg), [fn:count](/reference/fn/count), [fn:fold-left](/reference/fn/fold-left), [fn:max](/reference/fn/max)
