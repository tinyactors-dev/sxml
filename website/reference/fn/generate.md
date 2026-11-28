---
title: fn:generate
outline: [2, 3]
---

# fn:generate

<span class="ref-badge ref-missing">Not implemented</span>

Produces a sequence from an initial value and a step function: the initial value, then the step applied to it, then the step applied to that, and so on, until the step returns `()`. The step also receives the position of the current state, starting at 1, as an optional second argument. sxml does not implement it yet.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-generate)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:generate($init as item(), $step as fn(item(), xs:integer) as item()?) as item()*
```

## When to use it

In the specification it is the way to build a sequence whose length is not known in advance, possibly unbounded, such as `generate(1, fn($x) { $x * 2 })[1 to 10]`. With sxml, `while-do` or `do-until` with a sequence as the state, or a recursive function, do the same job for a bounded sequence.

## Examples

### The same sequence with while-do

```xquery
while-do(1, fn($seq) { foot($seq) lt 100 }, fn($seq) { ($seq, foot($seq) * 2) })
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

## Where sxml differs from the specification

The specification defines `fn:generate($init, $step)`, which here would return `1, 2, 4, 8, 16, 32, 64, 128`. sxml does not implement it yet: a call raises `XPST0017` (no function with this name and arity).

```xquery
generate(1, fn($x) { $x * 2 })[1 to 8]
```

sxml today raises `err:XPST0017`.

## Conformance

sxml does not implement this function yet: a call raises `err:XPST0017`.

- **Test suite:** no test set is named for this function

## See also

[fn:while-do](/reference/fn/while-do), [fn:do-until](/reference/fn/do-until), [fn:fold-left](/reference/fn/fold-left)
