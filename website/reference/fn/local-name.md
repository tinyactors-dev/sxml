---
title: fn:local-name
outline: [2, 3]
---

# fn:local-name

<span class="ref-badge ref-complete">Complete</span>

Returns a node's name without its prefix, as a string: `item` for `ex:item`. Nodes without a name, and the empty sequence, give `""`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-local-name)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:local-name($node as xnode()? := .) as xs:string
```

## When to use it

Handy for matching elements whatever their namespace, as in `//*[local-name() = "item"]`, though the wildcard step `//*:item` says the same more directly. To tell namespaces apart, use `namespace-uri` alongside it, or compare `node-name` values.

## Examples

```xquery
local-name(<ex:item xmlns:ex="http://example.com/ns"/>)
```

sxml prints:

```text
"item"
```

### Attributes and processing instructions

```xquery
local-name(attribute xml:lang { "en" }), local-name(<?render fast?>)
```

sxml prints:

```text
"lang"
"render"
```

### Unnamed nodes and no node at all

```xquery
local-name(text { "x" }), local-name(())
```

sxml prints:

```text
""
""
```

```xquery
local-name("item")
```

raises `err:XPTY0004`.

## Conformance

- **W3C QT4 test suite** (`fn-local-name`): 60 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:name](/reference/fn/name), [fn:namespace-uri](/reference/fn/namespace-uri), [fn:node-name](/reference/fn/node-name)
