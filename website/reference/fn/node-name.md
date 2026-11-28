---
title: fn:node-name
outline: [2, 3]
---

# fn:node-name

<span class="ref-badge ref-complete">Complete</span>

Returns the name of an element, attribute or processing instruction as an `xs:QName`, keeping its prefix and namespace URI; unnamed nodes (text, comments, documents) give the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-node-name)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:node-name($node as xnode()? := .) as xs:QName?
```

## When to use it

Use it when the namespace matters: compare names with `node-name($e) eq QName("http://example.com/ns", "item")`, or rebuild an element under the same name with `element { node-name($e) } { ... }`. For a string, use `name` (prefixed) or `local-name` (without the prefix).

## Examples

### The parts of the QName

```xquery
let $name := node-name(<ex:item xmlns:ex="http://example.com/ns"/>)
return (prefix-from-QName($name), namespace-uri-from-QName($name), local-name-from-QName($name))
```

sxml prints:

```text
"ex"
"http://example.com/ns"
"item"
```

### Names compare by namespace and local name, not by prefix

```xquery
node-name(<a:item xmlns:a="urn:x"/>) eq node-name(<b:item xmlns:b="urn:x"/>)
```

sxml prints:

```text
true()
```

### Copying an element under its own name

```xquery
let $e := <price currency="EUR">12</price>
return element { node-name($e) } { $e/@*, "13" }
```

sxml prints:

```text
<price currency="EUR">13</price>
```

### Unnamed nodes

```xquery
node-name(text { "x" }), node-name(comment { "x" }), node-name(document { () })
```

sxml prints:

```text

```

## Notes

- For a namespace node the result is the prefix as a QName with no namespace, and the empty sequence for the default namespace.

## Conformance

- **W3C QT4 test suite** (`fn-node-name`): 47 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:name](/reference/fn/name), [fn:local-name](/reference/fn/local-name), [fn:namespace-uri](/reference/fn/namespace-uri), [fn:QName](/reference/fn/QName)
