---
title: fn:apply
outline: [2, 3]
---

# fn:apply

<span class="ref-badge ref-complete">Complete</span>

Calls a function with its arguments taken from the members of an array: the first member is the first argument, and so on.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-apply)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:apply($function as fn(*), $arguments as array(*)) as item()*
```

## When to use it

Use it when the arguments are built at run time, or when the function's arity is not known where the call is written, such as a dispatch table of handlers taking different numbers of arguments. When the arguments are known, a plain dynamic call `$f($a, $b)` is clearer.

## Examples

```xquery
apply(concat#3, ["a", "b", "c"])
```

sxml prints:

```text
"abc"
```

### A member can be a whole sequence

```xquery
apply(sum#1, [(1, 2, 3)])
```

sxml prints:

```text
6
```

### Extra members are ignored

```xquery
apply(upper-case#1, ["paid", "ignored"])
```

sxml prints:

```text
"PAID"
```

### Too few members is an error

```xquery
apply(substring#2, ["orders"])
```

raises `err:FOAP0001`.

## Conformance

- **W3C QT4 test suite** (`fn-apply`): 21 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:partial-apply](/reference/fn/partial-apply), [fn:function-arity](/reference/fn/function-arity), [fn:for-each](/reference/fn/for-each)
