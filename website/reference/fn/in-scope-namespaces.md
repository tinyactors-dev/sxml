---
title: fn:in-scope-namespaces
outline: [2, 3]
---

# fn:in-scope-namespaces

<span class="ref-badge ref-complete">Complete</span>

Returns every namespace binding in force on an element as a map from prefix to namespace URI, with `""` as the key of the default namespace. The `xml` prefix is always there.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-in-scope-namespaces)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:in-scope-namespaces($element as element()) as map((xs:NCName | enum('')), xs:anyURI)
```

## When to use it

Use it to resolve prefixes that occur in content, such as a QName in an attribute value (`xsi:type="ex:Order"`), or to copy an element's namespace context elsewhere. For a single prefix, `namespace-uri-for-prefix` is shorter.

## Examples

### Bindings are inherited from ancestors

```xquery
in-scope-namespaces(<a xmlns="http://example.org/one" xmlns:z="http://example.org/two"><b/></a>/*:b)
```

sxml prints:

```text
{"xml":"http://www.w3.org/XML/1998/namespace","":"http://example.org/one","z":"http://example.org/two"}
```

### An inner binding wins

```xquery
in-scope-namespaces(<a xmlns:p="urn:outer"><b xmlns:p="urn:inner"/></a>/b)?p
```

sxml prints:

```text
"urn:inner"
```

### Only elements have namespaces

```xquery
in-scope-namespaces(text { "x" })
```

raises `err:XPTY0004`.

## Notes

- The argument is required and must be one element: the empty sequence raises `XPTY0004`. The order of the map's entries is not defined; sxml lists `xml` first.

## Conformance

- **W3C QT4 test suite** (`fn-in-scope-namespaces`): 13 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:in-scope-prefixes](/reference/fn/in-scope-prefixes), [fn:namespace-uri-for-prefix](/reference/fn/namespace-uri-for-prefix), [fn:resolve-QName](/reference/fn/resolve-QName)
