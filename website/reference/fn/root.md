---
title: fn:root
outline: [2, 3]
---

# fn:root

<span class="ref-badge ref-complete">Complete</span>

Returns the top of the tree a node belongs to: the document node for a parsed document, the outermost element for a tree built without one (a node with no parent is its own root), or the root JNode for a value navigated with `jtree`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-root)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:root($node as node()? := .) as node()?
```

## When to use it

Use it to go from any node to its whole document, for instance to look something up elsewhere in it: `root($item)//customer[@id = $item/@customer]`. The leading `/` of a path means `root(.)` treated as a document node, so `root()` also works where `/` would raise an error because the tree has no document node.

## Examples

### A parsed document's root is its document node

```xquery
let $doc := parse-xml('<a><b id="1"/></a>')
return root($doc//@id) is $doc
```

sxml prints:

```text
true()
```

### A constructed element without a document

```xquery
root(<order><item/></order>/item) ! name()
```

sxml prints:

```text
"order"
```

### JNodes have a root too

```xquery
jvalue(root(jtree({ "a": { "b": 1 } })/a/b))
```

sxml prints:

```text
{"a":{"b":1}}
```

```xquery
root(1)
```

raises `err:XPTY0004`.

## Notes

- `root(())` is the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-root`): 43 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:path](/reference/fn/path), [fn:jtree](/reference/fn/jtree), [fn:document-uri](/reference/fn/document-uri)
