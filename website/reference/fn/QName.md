---
title: fn:QName
outline: [2, 3]
---

# fn:QName

<span class="ref-badge ref-complete">Complete</span>

Makes an `xs:QName` from a namespace URI and a name that may carry a prefix, without needing that prefix to be declared anywhere.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions to create a QName](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-QName)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:QName($uri as xs:string?, $qname as xs:string) as xs:QName
```

## When to use it

Use it to build names at run time: for computed element and attribute constructors, or to compare against `node-name()`. When the name is text such as `Q{uri}local` or uses prefixes in scope, use `parse-QName`; to resolve a prefix against an element's namespaces, use `resolve-QName`.

## Examples

### Its parts

```xquery
let $q := QName("http://example.com/ns", "ex:item")
return (prefix-from-QName($q), local-name-from-QName($q), expanded-QName($q))
```

sxml prints:

```text
"ex"
"item"
"Q{http://example.com/ns}item"
```

### Naming a computed element

```xquery
element { QName("http://example.com/ns", "ex:item") } { "x" }
```

sxml prints:

```text
<ex:item xmlns:ex="http://example.com/ns">x</ex:item>
```

### The prefix does not take part in comparison

```xquery
QName("http://example.com/ns", "a:item") eq QName("http://example.com/ns", "b:item")
```

sxml prints:

```text
true()
```

### A prefix needs a namespace

```xquery
QName((), "ex:item")
```

raises `err:FOCA0002`.

## Notes

- An empty URI, `""` or `()`, gives a name in no namespace; the second argument must then have no prefix.

## Conformance

- **W3C QT4 test suite** (`fn-QName`): 34 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:parse-QName](/reference/fn/parse-QName), [fn:resolve-QName](/reference/fn/resolve-QName), [fn:expanded-QName](/reference/fn/expanded-QName), [fn:node-name](/reference/fn/node-name), [fn:local-name-from-QName](/reference/fn/local-name-from-QName)
