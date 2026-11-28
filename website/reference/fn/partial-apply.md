---
title: fn:partial-apply
outline: [2, 3]
---

# fn:partial-apply

<span class="ref-badge ref-complete">Complete</span>

Fixes some arguments of a function, given as a map from argument position to value, and returns a function of the remaining arguments.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-partial-apply)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:partial-apply($function as fn(*), $arguments as map(xs:integer, item()*)) as fn(*)
```

## When to use it

It does what the placeholder syntax `$f(?, "x", ?)` does, but works when the arity or the positions to fix are only known at run time. With a literal call, the placeholder syntax is shorter.

## Examples

### Fixing the second argument

```xquery
let $join := partial-apply(concat#3, { 2: "-" }) return $join("A1", "2026")
```

sxml prints:

```text
"A1-2026"
```

### The result has fewer parameters

```xquery
function-arity(partial-apply(substring#3, { 2: 1, 3: 3 }))
```

sxml prints:

```text
1
```

### Every argument fixed

```xquery
partial-apply(substring#3, { 1: "orders", 2: 1, 3: 3 })()
```

sxml prints:

```text
"ord"
```

## Where sxml differs from the specification

The specification declares `$arguments` as `map(xs:integer, item()*)` and ignores keys below 1, as it ignores keys above the arity. sxml raises a type error for a key of 0 or less.

```xquery
partial-apply(concat#3, { 0: "x" })
```

sxml today raises `err:XPTY0004`.

## Notes

- Keys above the function's arity are ignored, not rejected, so a misspelled position fails silently.

## Conformance

- **W3C QT4 test suite** (`fn-partial-apply`): 17 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:apply](/reference/fn/apply), [fn:function-arity](/reference/fn/function-arity)
