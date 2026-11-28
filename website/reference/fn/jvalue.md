---
title: fn:jvalue
outline: [2, 3]
---

# fn:jvalue

<span class="ref-badge ref-partial">Partial</span>

Unwraps a JNode, returning the map entry's value or array member it stands for: a string, a number, or a whole map or array.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on JNodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-jvalue)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:jvalue($input as item()? := .) as item()*
```

## When to use it

Often unnecessary: arithmetic, comparisons and functions that want an atomic value, a map or an array unwrap a JNode by themselves (`jtree({ "a": 1 })/a + 1` is 2). Call it where nothing does: in a condition, before `count` or `deep-equal`, or to return the plain values of a search.

## Examples

### The values of a search

```xquery
{ "customer": { "name": "Ada" }, "items": [ { "name": "pen" } ] }//name ! jvalue()
```

sxml prints:

```text
"Ada"
"pen"
```

### A member that is an array comes back whole

```xquery
[ [ 4, 18 ], [ 30, 4, 22 ] ]/descendant::jnode(*, array(*))[. > 25] ! jvalue()
```

sxml prints:

```text
[30,4,22]
```

### In a condition the JNode is not unwrapped

```xquery
let $flags := [ false() ]
return (if ($flags/*[1]) then "exists" else "missing",
        if (jvalue($flags/*[1])) then "true" else "false")
```

sxml prints:

```text
"exists"
"false"
```

## Where sxml differs from the specification

F&O 4.0 declares `$input as item()?` and returns an item that is not a JNode unchanged, so `jvalue(1)` is `1`. sxml declares `jnode()?` and raises a type error for any other item.

```xquery
jvalue(1)
```

sxml today raises `err:XPTY0004`.

## Conformance

- **W3C QT4 test suite** (`fn-jvalue`): 16 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 1 failed, 0 not run here
- **Declared type:** parameter $input: the specification declares item()?, sxml jnode()?

::: details The specification's examples that fail
```xquery
let $data := { "a": 1, "b": [ 2, 3 ] }
return ($data/a, $data?b?*, $data/b/*) ! jvalue()
```

The specification expects:

```text
1, 2, 3, 2, 3
```

sxml gives:

```text
ERROR http://www.w3.org/2005/xqt-errors XPTY0004 The value does not match the required type (XPath 4.0, section 3.4, coercion rules)
```

:::

## See also

[fn:jkey](/reference/fn/jkey), [fn:jtree](/reference/fn/jtree), [fn:data](/reference/fn/data)
