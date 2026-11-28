---
title: fn:namespace-uri-from-QName
outline: [2, 3]
---

# fn:namespace-uri-from-QName

<span class="ref-badge ref-complete">Complete</span>

Returns the namespace URI of an `xs:QName`, as an `xs:anyURI`; the zero-length URI when the name is in no namespace.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions and operators on QNames](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-namespace-uri-from-QName)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:namespace-uri-from-QName($value as xs:QName?) as xs:anyURI?
```

## When to use it

Use it to tell names from different vocabularies apart, for example to dispatch on the namespace of an element's name. For a node, `namespace-uri($node)` is shorter.

## Examples

### A namespace, and none

```xquery
namespace-uri-from-QName(QName("http://example.com/ns", "ex:item")),
namespace-uri-from-QName(QName("", "item"))
```

sxml prints:

```text
"http://example.com/ns"
""
```

### The namespace of a built-in type name

```xquery
namespace-uri-from-QName(xs:QName("xs:integer"))
```

sxml prints:

```text
"http://www.w3.org/2001/XMLSchema"
```

## Notes

- A name in no namespace gives `""`, not `()`; only `()` as argument gives `()`.

## Conformance

- **W3C QT4 test suite** (`fn-namespace-uri-from-QName`): 28 passed, 0 failed, 0 errors, 2 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:local-name-from-QName](/reference/fn/local-name-from-QName), [fn:prefix-from-QName](/reference/fn/prefix-from-QName), [fn:namespace-uri](/reference/fn/namespace-uri), [fn:expanded-QName](/reference/fn/expanded-QName)
