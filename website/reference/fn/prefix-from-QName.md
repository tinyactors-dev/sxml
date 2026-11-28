---
title: fn:prefix-from-QName
outline: [2, 3]
---

# fn:prefix-from-QName

<span class="ref-badge ref-complete">Complete</span>

Returns the prefix of an `xs:QName`, as an `xs:NCName`, or the empty sequence when the name has none.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions and operators on QNames](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-prefix-from-QName)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:prefix-from-QName($value as xs:QName?) as xs:NCName?
```

## When to use it

The prefix is only a hint kept with the name for serialization; it plays no part in comparing names. Use the namespace URI, with `namespace-uri-from-QName`, to decide what a name means.

## Examples

### With and without a prefix

```xquery
prefix-from-QName(QName("http://example.com/ns", "ex:item")),
prefix-from-QName(QName("http://example.com/ns", "item"))
```

sxml prints:

```text
"ex"
```

### The prefix of an element's name

With this document as the context item:

```xml
<ex:order xmlns:ex="http://example.com/ns"/>
```

```xquery
prefix-from-QName(node-name(/*))
```

sxml prints:

```text
"ex"
```

## Notes

- The argument must be an `xs:QName`, not a string; for a string, use `substring-before($name, ":")` or parse it first.

## Conformance

- **W3C QT4 test suite** (`fn-prefix-from-QName`): 27 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:local-name-from-QName](/reference/fn/local-name-from-QName), [fn:namespace-uri-from-QName](/reference/fn/namespace-uri-from-QName), [fn:QName](/reference/fn/QName), [fn:node-name](/reference/fn/node-name)
