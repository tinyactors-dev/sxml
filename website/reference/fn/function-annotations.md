---
title: fn:function-annotations
outline: [2, 3]
---

# fn:function-annotations

<span class="ref-badge ref-complete">Complete</span>

Returns the annotations of a function item, such as `%private` or an application's own `%local:deprecated("0.1")`, as a sequence of single-entry maps from the annotation's QName to its values.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing function items](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-function-annotations)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:function-annotations($function as fn(*)) as map(xs:QName, xs:anyAtomicType*)*
```

## When to use it

Use it to read metadata an application attaches to functions, for example to find the deprecated functions of a module. When the names are unique, `map:merge` turns the result into one map.

## Examples

### An annotation with values

```xquery
map:merge(function-annotations(%local:deprecated("0.1", "0.2") fn() { }))
```

sxml prints:

```text
{#Q{http://www.w3.org/2005/xquery-local-functions}deprecated:("0.1","0.2")}
```

### An annotation without values maps to the empty sequence

```xquery
declare %private function local:inc($c) { $c + 1 };
function-annotations(local:inc#1)
```

sxml prints:

```text
{#Q{http://www.w3.org/2012/xquery}private:()}
```

### Built-in functions have none

```xquery
function-annotations(upper-case#1)
```

sxml prints:

```text

```

## Notes

- The result is a sequence, not one map, because a function may carry the same annotation twice; their order is kept.

## Conformance

- **W3C QT4 test suite** (`fn-function-annotations`): 23 passed, 0 failed, 0 errors, 2 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:function-name](/reference/fn/function-name), [fn:function-arity](/reference/fn/function-arity), [map:merge](/reference/map/merge)
