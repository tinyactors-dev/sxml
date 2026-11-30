---
title: fn:function-arity
outline: [2, 3]
---

# fn:function-arity

<span class="ref-badge ref-complete">Complete</span>

Returns how many arguments a function item takes. A map or an array is a function of one argument, its key or index.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing function items](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-function-arity)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:function-arity($function as fn(*)) as xs:integer
```

## When to use it

Use it in higher-order code that accepts callbacks of different shapes, to decide how many arguments to pass.

## Examples

```xquery
function-arity(substring#2), function-arity(fn($a, $b, $c) { $a })
```

sxml prints:

```text
2
3
```

### A partial application takes the remaining arguments

```xquery
function-arity(substring(?, 2))
```

sxml prints:

```text
1
```

### Maps and arrays

```xquery
function-arity({ "a": 1 }), function-arity([1, 2, 3])
```

sxml prints:

```text
1
1
```

### Calling with the arity it reports

With `$callbacks` bound to:

```xquery
(upper-case#1, concat#2)
```

```xquery
for $f in $callbacks
return if (function-arity($f) = 1) then $f("a") else $f("a", "b")
```

sxml prints:

```text
"A"
"ab"
```

## Notes

- A function with optional parameters has a function item per arity: `concat#3` has arity 3, and `function-arity` of it says 3.

## Conformance

- **W3C QT4 test suite** (`fn-function-arity`): 20 passed, 0 failed, 0 errors, 1 wrong error codes, 2 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:function-name](/reference/fn/function-name), [fn:function-lookup](/reference/fn/function-lookup), [fn:apply](/reference/fn/apply)
