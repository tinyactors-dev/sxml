---
title: fn:jvalue
outline: [2, 3]
---

# fn:jvalue

<span class="ref-badge ref-complete">Complete</span>

Unwraps a JNode, returning the map entry's value or array member it stands for. An ordinary item passes through unchanged.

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

### An ordinary item passes through

```xquery
jvalue(1)
```

sxml prints:

```text
1
```

## Conformance

- **W3C QT4 test suite** (`fn-jvalue`): 14 passed, 2 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

::: details Test suite discrepancies

- `fn-jvalue/fn-jvalue-902` (XP40 XQ40, fail). F&O 4.0 accepts item()? and returns an XML node unchanged. The fixture expects a type error for that node.
- `fn-jvalue/fn-jvalue-904` (XP40 XQ40, fail). F&O 4.0 accepts item()? and returns an XML node unchanged. The fixture expects a type error for that node.

:::

## See also

[fn:jkey](/reference/fn/jkey), [fn:jtree](/reference/fn/jtree), [fn:data](/reference/fn/data)
