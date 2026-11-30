---
title: fn:function-name
outline: [2, 3]
---

# fn:function-name

<span class="ref-badge ref-complete">Complete</span>

Returns the name of a function item as an `xs:QName`, or the empty sequence for an anonymous function, a partial application, a map or an array.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing function items](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-function-name)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:function-name($function as fn(*)) as xs:QName?
```

## When to use it

Useful for logging and debugging higher-order code: which function was passed in. Two function items cannot be compared with `=`, but their names can.

## Examples

### A named function reference

```xquery
function-name(substring#2)
```

sxml prints:

```text
#fn:substring
```

### Anonymous functions have no name

```xquery
function-name(fn($x) { $x + 1 }), function-name(substring(?, 2))
```

sxml prints:

```text

```

### Constructor functions are named after their type

```xquery
function-name(xs:integer#1)
```

sxml prints:

```text
#xs:integer
```

## Conformance

- **W3C QT4 test suite** (`fn-function-name`): 28 passed, 0 failed, 0 errors, 1 wrong error codes, 1 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:function-arity](/reference/fn/function-arity), [fn:function-lookup](/reference/fn/function-lookup), [fn:function-annotations](/reference/fn/function-annotations)
