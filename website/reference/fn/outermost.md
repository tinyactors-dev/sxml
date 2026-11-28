---
title: fn:outermost
outline: [2, 3]
---

# fn:outermost

<span class="ref-badge ref-complete">Complete</span>

Keeps the nodes of a sequence that are not inside another node of the sequence, in document order without duplicates: of a set of nested sections, the top-level ones.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on sequences of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-outermost)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:outermost($nodes as node()*) as node()*
```

## When to use it

Use it to process each nested structure once, from its top, for example `outermost(//section)` when sections may contain sections. The XSLT streaming rules allow it in places where `//section` alone is not. The opposite is `innermost`.

## Examples

### The outermost of nested elements

```xquery
parse-xml('<div id="a"><div id="b"><div id="c"/></div></div>')//div
=> outermost() => for-each(fn { string(@id) })
```

sxml prints:

```text
"a"
```

### Separate trees each keep their top

```xquery
let $doc := parse-xml('<doc><s n="1"><s n="2"/></s><s n="3"/></doc>')
return outermost($doc//s) ! string(@n)
```

sxml prints:

```text
"1"
"3"
```

### Arrays inside arrays, through jtree

```xquery
outermost(jtree([ [ 1, [ 2 ] ], [ 3 ] ])//*[jvalue(.) instance of array(*)]) ! jvalue(.)
```

sxml prints:

```text
[1,[2]]
[3]
```

## Conformance

- **W3C QT4 test suite** (`fn-outermost`): 55 passed, 0 failed, 0 errors, 7 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:innermost](/reference/fn/innermost), [fn:distinct-ordered-nodes](/reference/fn/distinct-ordered-nodes)
