---
title: fn:generate
outline: [2, 3]
---

# fn:generate

<span class="ref-badge ref-complete">Complete</span>

Produces a sequence from an initial item and a step function. Each step receives the current item and its position, starting at 1. An empty step result ends the sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-generate)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:generate($init as item(), $step as fn(item(), xs:integer) as item()?) as item()*
```

## When to use it

Use a one-argument step when the position is unnecessary. With one consumer, a single position, integer range, or bounded slice can discard skipped items as it goes. The bound can come from a runtime parameter. A direct `starts-with-subsequence` call stops at the first mismatch. Operations that read the entire sequence require a terminating step.

## Examples

### Take the first eight powers of two

```xquery
generate(1, fn { . * 2 })[1 to 8]
```

sxml prints:

```text
1
2
4
8
16
32
64
128
```

### Use the step position and stop explicitly

```xquery
generate(1, fn($value, $position) { if ($position lt 5) { $value + $position } })
```

sxml prints:

```text
1
2
4
7
11
```

### Use a bound supplied at runtime

```xquery
let $take := fn($n as xs:integer) {
  subsequence(generate(1, fn { . * 2 }), 1, $n)
}
return $take(4)
```

sxml prints:

```text
1
2
4
8
```

### Stop at the first prefix mismatch

```xquery
starts-with-subsequence(generate(0, fn { error() }), (1, 2))
```

sxml prints:

```text
false()
```

## Conformance

- **Test suite:** no test set is named for this function

## See also

[fn:subsequence](/reference/fn/subsequence), [fn:slice](/reference/fn/slice), [fn:starts-with-subsequence](/reference/fn/starts-with-subsequence), [fn:scan](/reference/fn/scan)
