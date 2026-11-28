---
title: fn:distinct-ordered-nodes
outline: [2, 3]
---

# fn:distinct-ordered-nodes

<span class="ref-badge ref-complete">Complete</span>

Removes repeated nodes from a sequence (by identity, not by value) and puts the rest in document order: what a path step or the `|` operator does to its result, as a function.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on sequences of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-distinct-ordered-nodes)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:distinct-ordered-nodes($nodes as node()*) as node()*
```

## When to use it

Use it after combining node sequences with `,`, which keeps duplicates and the order you wrote, when you want the result of a union instead. It works on JNodes too. For atomic values, use `distinct-values`.

## Examples

### Duplicates go, document order comes back

```xquery
let $x := parse-xml("<a><b><c/></b><c/></a>")
return distinct-ordered-nodes(($x//c, $x//b, $x//a, $x//b)) ! name()
```

sxml prints:

```text
"a"
"b"
"c"
"c"
```

### The same JNode reached twice

```xquery
let $j := jtree([ "x", "y" ])
return distinct-ordered-nodes(($j/*[2], $j/*[1], $j/*[2])) ! jvalue(.)
```

sxml prints:

```text
"x"
"y"
```

### Only nodes

```xquery
distinct-ordered-nodes((1, 2))
```

raises `err:XPTY0004`.

## Notes

- Two equal-looking nodes are still distinct: the two `c` elements above are both kept.

## Conformance

- **W3C QT4 test suite** (`fn-distinct-ordered-nodes`): 10 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:distinct-values](/reference/fn/distinct-values), [fn:innermost](/reference/fn/innermost), [fn:outermost](/reference/fn/outermost)
