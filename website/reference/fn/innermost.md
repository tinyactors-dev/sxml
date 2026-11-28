---
title: fn:innermost
outline: [2, 3]
---

# fn:innermost

<span class="ref-badge ref-complete">Complete</span>

Keeps the nodes of a sequence that contain no other node of the sequence, in document order without duplicates: of a set of nested sections, the deepest ones.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on sequences of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-innermost)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:innermost($nodes as node()*) as node()*
```

## When to use it

Use it to find the leaves of a nested structure among selected nodes, for example the most specific `div` around each piece of text. The opposite is `outermost`.

## Examples

### The deepest of nested elements

```xquery
parse-xml('<div id="a"><div id="b"><div id="c"/></div></div>')//div
=> innermost() => for-each(fn { string(@id) })
```

sxml prints:

```text
"c"
```

### Two branches, one leaf each

```xquery
let $doc := parse-xml('<s n="1"><s n="2"/><s n="3"><s n="4"/></s></s>')
return innermost($doc//s) ! string(@n)
```

sxml prints:

```text
"2"
"4"
```

### An attribute counts as inside its element

```xquery
let $doc := parse-xml('<s id="1"><s id="2"/></s>')
return innermost(($doc//s, $doc//@id)) ! name()
```

sxml prints:

```text
"id"
"id"
```

## Conformance

- **W3C QT4 test suite** (`fn-innermost`): 58 passed, 0 failed, 0 errors, 6 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:outermost](/reference/fn/outermost), [fn:distinct-ordered-nodes](/reference/fn/distinct-ordered-nodes)
