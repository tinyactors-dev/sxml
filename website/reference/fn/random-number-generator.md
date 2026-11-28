---
title: fn:random-number-generator
outline: [2, 3]
---

# fn:random-number-generator

<span class="ref-badge ref-complete">Complete</span>

Returns a random number generator as a record: `number`, a double from 0 up to 1, `next()` for the following generator, `take($n)` for several numbers at once, and `permute($seq)` to shuffle a sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Random Numbers](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-random-number-generator)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:random-number-generator($seed as xs:anyAtomicType? := ()) as fn:random-number-generator-record
```

## When to use it

XPath has no mutable state, so a generator does not change: it holds one number, and `?next()` returns a new generator with the next one. Use `?take(10)` when you know how many numbers you need, and `?permute` to shuffle or draw a sample, as in `$rng?permute($items)[1 to 3]`.

Pass a seed (any atomic value) to get the same numbers on every run, for tests and reproducible samples. Without one, each run uses a different seed.

## Examples

### A number from 0 up to 1

```xquery
let $n := random-number-generator(42)?number return $n ge 0 and $n lt 1
```

sxml prints:

```text
true()
```

### The same seed gives the same numbers

```xquery
deep-equal(random-number-generator(42)?take(5), random-number-generator(42)?take(5))
```

sxml prints:

```text
true()
```

### Ten rolls of a die

```xquery
random-number-generator(7)?take(10) ! (xs:integer(floor(. * 6)) + 1) => every(fn($roll) { $roll = 1 to 6 })
```

sxml prints:

```text
true()
```

### A shuffle keeps every item

```xquery
random-number-generator(1)?permute(1 to 5) => sort()
```

sxml prints:

```text
1
2
3
4
5
```

## Notes

- A generator is a value: asking it twice gives the same answer. `$rng?number` and `$rng?next()?number` differ, but `$rng?next()?number` called twice is the same number. Thread the generator through a recursion or a fold to draw an unknown number of values.
- The specification promises nothing about the quality of the numbers: do not use them for passwords or keys.

## Conformance

- **W3C QT4 test suite** (`fn-random-number-generator`): 57 passed, 0 failed, 0 errors, 4 not run
- **The specification's examples:** 0 passed, 0 failed, 4 not run here

## See also

[fn:sort](/reference/fn/sort), [fn:subsequence](/reference/fn/subsequence)
