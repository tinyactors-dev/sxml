---
title: fn:name
outline: [2, 3]
---

# fn:name

<span class="ref-badge ref-complete">Complete</span>

Returns a node's name as written, prefix included, as a string: `ex:item`. Nodes without a name, and the empty sequence, give `""`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-name)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:name($node as xnode()? := .) as xs:string
```

## When to use it

Good for messages and debugging output. Do not use it to test which element you have: the prefix is the document author's choice, and an element in a default namespace has no prefix at all. Compare `node-name` values, or `local-name` and `namespace-uri`, instead.

## Examples

```xquery
name(<ex:item xmlns:ex="http://example.com/ns"/>), name(attribute xml:lang { "en" })
```

sxml prints:

```text
"ex:item"
"xml:lang"
```

### The default namespace leaves no trace in the name

```xquery
name(<item xmlns="http://example.com/ns"/>)
```

sxml prints:

```text
"item"
```

### Unnamed nodes and no node at all

```xquery
name(comment { "x" }), name(())
```

sxml prints:

```text
""
""
```

## Conformance

- **W3C QT4 test suite** (`fn-name`): 34 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:local-name](/reference/fn/local-name), [fn:node-name](/reference/fn/node-name), [fn:namespace-uri](/reference/fn/namespace-uri), [fn:path](/reference/fn/path)
