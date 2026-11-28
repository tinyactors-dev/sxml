---
title: fn:op
outline: [2, 3]
---

# fn:op

<span class="ref-badge ref-complete">Complete</span>

Turns the name of a binary operator, such as `"+"`, `"||"` or `"union"`, into a function of two arguments that applies it: `op("+")` is `fn($x, $y) { $x + $y }`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Dynamic evaluation](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-op)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:op($operator as xs:string) as fn(item()*, item()*) as item()*
```

## When to use it

Use it wherever a two-argument callback is wanted and an operator does the job: `fold-left`, `for-each-pair`, `sort-with`, or a `duplicates` combiner. It also lets a program choose the operator at run time, as in `op($rule?compare)($value, $rule?limit)`.

## Examples

### Pairwise sums

```xquery
for-each-pair(21 to 25, 1 to 5, op("+"))
```

sxml prints:

```text
22
24
26
28
30
```

### A product with fold-left

```xquery
fold-left(1 to 5, 1, op("*"))
```

sxml prints:

```text
120
```

### An operator chosen by data

```xquery
let $rule := { "compare": "<=", "limit": 100 }
return op($rule?compare)(80, $rule?limit)
```

sxml prints:

```text
true()
```

### Not an operator

```xquery
op("**")
```

raises `err:XPTY0004`.

## Where sxml differs from the specification

F&O 4.0 lists `"but with"` among the operators `fn:op` knows. sxml does not know it yet.

```xquery
op("but with")
```

sxml today raises `err:XPTY0004`.

## Notes

- `op("and")`, `op("or")` and `op("otherwise")` are ordinary function calls: both arguments are evaluated first, so an error in the second one is raised even where the operator itself would not look at it.

## Conformance

- **W3C QT4 test suite** (`fn-op`): 35 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:for-each-pair](/reference/fn/for-each-pair), [fn:fold-left](/reference/fn/fold-left), [fn:sort-with](/reference/fn/sort-with)
