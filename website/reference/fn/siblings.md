---
title: fn:siblings
outline: [2, 3]
---

# fn:siblings

<span class="ref-badge ref-complete">Complete</span>

Returns a node together with all its siblings, that is every child of its parent, in document order. A node without a parent, and an attribute, give just the node itself.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-siblings)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:siblings($node as node()? := .) as node()*
```

## When to use it

A shorthand for `$node/(preceding-sibling::node() | following-sibling-or-self::node())`. Remember that text nodes are siblings too; filter with `[self::*]` to keep only elements.

## Examples

### Text and processing instructions count

```xquery
siblings(<p>A<b/>text<?pi x?></p>/b) ! (if (self::text()) then "text" else name())
```

sxml prints:

```text
"text"
"b"
"text"
"pi"
```

### Only the elements

```xquery
siblings(<list><item n="1"/><item n="2"/>, <item n="3"/></list>/item[2])[self::*]/@n ! string()
```

sxml prints:

```text
"1"
"2"
"3"
```

### Attributes have no siblings

```xquery
siblings(<p x="X" y="Y"/>/@x) ! string()
```

sxml prints:

```text
"X"
```

### Members of an array, through jtree

```xquery
siblings(jtree([ 1, 2, 3 ])/*[2]) ! jvalue(.)
```

sxml prints:

```text
1
2
3
```

## Conformance

- **W3C QT4 test suite** (`fn-siblings`): 18 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:has-children](/reference/fn/has-children), [fn:root](/reference/fn/root), [fn:jtree](/reference/fn/jtree)
