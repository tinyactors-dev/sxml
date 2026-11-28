---
title: fn:function-lookup
outline: [2, 3]
---

# fn:function-lookup

<span class="ref-badge ref-complete">Complete</span>

Finds a function by its name and arity at run time and returns it as a function item, or the empty sequence when there is no such function.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing function items](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-function-lookup)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:function-lookup($name as xs:QName, $arity as xs:integer) as fn(*)?
```

## When to use it

Use it when the name of the function to call is only known at run time, such as an operation named in the input, or to call a function of a library module only if the version imported has it: a static call to a missing function is a compile-time error, a lookup is not.

## Examples

### Choosing a function by name

```xquery
for $op in ("upper-case", "lower-case")
return function-lookup(QName("http://www.w3.org/2005/xpath-functions", $op), 1)("Mixed")
```

sxml prints:

```text
"MIXED"
"mixed"
```

### The arity must match

```xquery
exists(function-lookup(#fn:upper-case, 1)), exists(function-lookup(#fn:upper-case, 2))
```

sxml prints:

```text
true()
false()
```

### Functions the query declares are found too

```xquery
declare function local:twice($x) { 2 * $x };
function-lookup(xs:QName("local:twice"), 1)(21)
```

sxml prints:

```text
42
```

## Notes

- A function that needs the focus, such as `fn:name#0`, looked up where there is no context value raises `XPDY0002` when it is called.
- `#fn:upper-case` is a QName literal, a shorter way to write `xs:QName("fn:upper-case")`.

## Conformance

- **W3C QT4 test suite** (`fn-function-lookup`): 677 passed, 0 failed, 0 errors, 7 not run
- **The specification's examples:** 1 passed, 0 failed, 2 not run here

## See also

[fn:function-name](/reference/fn/function-name), [fn:function-arity](/reference/fn/function-arity), [fn:apply](/reference/fn/apply)
