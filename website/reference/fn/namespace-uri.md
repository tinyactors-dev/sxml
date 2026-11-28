---
title: fn:namespace-uri
outline: [2, 3]
---

# fn:namespace-uri

<span class="ref-badge ref-complete">Complete</span>

Returns the namespace URI of an element's or attribute's name, as an `xs:anyURI`; a name in no namespace, an unnamed node and the empty sequence give the zero-length URI.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-namespace-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:namespace-uri($node as xnode()? := .) as xs:anyURI
```

## When to use it

Pair it with `local-name` to identify an element independently of its prefix. The result is never the empty sequence, so test it with `namespace-uri($e) = ""` rather than `empty(...)`.

## Examples

### Prefixed and default namespaces

```xquery
namespace-uri(<ex:item xmlns:ex="urn:example"/>), namespace-uri(<item xmlns="urn:default"/>)
```

sxml prints:

```text
"urn:example"
"urn:default"
```

### Unprefixed attributes are in no namespace

```xquery
namespace-uri(<item xmlns="urn:default" id="1"/>/@id)
```

sxml prints:

```text
""
```

```xquery
namespace-uri(attribute xml:lang { "en" })
```

sxml prints:

```text
"http://www.w3.org/XML/1998/namespace"
```

## Notes

- An attribute without a prefix is in no namespace even when its element sits in a default namespace.

## Conformance

- **W3C QT4 test suite** (`fn-namespace-uri`): 34 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:local-name](/reference/fn/local-name), [fn:node-name](/reference/fn/node-name), [fn:namespace-uri-for-prefix](/reference/fn/namespace-uri-for-prefix), [fn:namespace-uri-from-QName](/reference/fn/namespace-uri-from-QName)
