---
title: fn:while-do
outline: [2, 3]
---

# fn:while-do

<span class="ref-badge ref-complete">Complete</span>

Applies a function to a value repeatedly as long as a condition holds, testing before each step, and returns the first value for which the condition is false.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-while-do)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:while-do(
  $input as item()*,
  $predicate as fn($input as item()*, $pos as xs:integer) as xs:boolean?,
  $action as fn($input as item()*, $pos as xs:integer) as item()*
) as item()*
```

## When to use it

A loop without recursion. Since the test comes first, an input that already fails it is returned unchanged; `do-until` runs the action at least once. Both functions also get the iteration number, starting at 1.

## Examples

### Doubling while at most 100

```xquery
while-do(1, fn($x) { $x le 100 }, fn($x) { $x * 2 })
```

sxml prints:

```text
128
```

### The test comes first

```xquery
while-do(1000, fn($x) { $x le 100 }, fn($x) { $x * 2 })
```

sxml prints:

```text
1000
```

### Removing a prefix as often as it occurs

```xquery
while-do("re-re-order", starts-with(?, "re-"), substring(?, 4))
```

sxml prints:

```text
"order"
```

### A fixed number of steps

```xquery
while-do(2, fn($x, $pos) { $pos le 3 }, fn($x) { $x * $x })
```

sxml prints:

```text
256
```

## Conformance

- **W3C QT4 test suite** (`fn-while-do`): 30 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:do-until](/reference/fn/do-until), [fn:fold-left](/reference/fn/fold-left), [fn:take-while](/reference/fn/take-while)
