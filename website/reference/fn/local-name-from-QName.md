---
title: fn:local-name-from-QName
outline: [2, 3]
---

# fn:local-name-from-QName

<span class="ref-badge ref-complete">Complete</span>

Returns the local part of an `xs:QName`, the name without prefix or namespace, as an `xs:NCName`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions and operators on QNames](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-local-name-from-QName)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:local-name-from-QName($value as xs:QName?) as xs:NCName?
```

## When to use it

For a node, `local-name($node)` gives the same string directly. Use this function when you already hold a QName, for example one built with `QName` or read with `resolve-QName`.

## Examples

### The local part

```xquery
local-name-from-QName(QName("http://example.com/ns", "ex:item"))
```

sxml prints:

```text
"item"
```

### From an element's name

With this document as the context item:

```xml
<ex:order xmlns:ex="http://example.com/ns"/>
```

```xquery
local-name-from-QName(node-name(/*)) eq local-name(/*)
```

sxml prints:

```text
true()
```

### A string is not a QName

```xquery
local-name-from-QName("ex:item")
```

raises `err:XPTY0004`.

## Conformance

- **W3C QT4 test suite** (`fn-local-name-from-QName`): 27 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:prefix-from-QName](/reference/fn/prefix-from-QName), [fn:namespace-uri-from-QName](/reference/fn/namespace-uri-from-QName), [fn:local-name](/reference/fn/local-name), [fn:node-name](/reference/fn/node-name)
