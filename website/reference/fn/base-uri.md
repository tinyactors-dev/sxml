---
title: fn:base-uri
outline: [2, 3]
---

# fn:base-uri

<span class="ref-badge ref-complete">Complete</span>

Returns the URI that relative references inside a node are resolved against: its `xml:base` attributes, resolved up the ancestors, on top of the URI of the document the node came from.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-base-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:base-uri($node as xnode()? := .) as xs:anyURI?
```

## When to use it

Pass it to `resolve-uri` to turn a relative link found in a document (an `href`, an `src`) into an absolute URI. For the URI the document itself was loaded from, use `document-uri`, which ignores `xml:base`.

## Examples

### xml:base attributes nest

```xquery
base-uri(<a xml:base="http://example.com/docs/"><b xml:base="ch1/"/></a>/b)
```

sxml prints:

```text
"http://example.com/docs/ch1/"
```

### Resolving a relative link

```xquery
let $doc := <doc xml:base="http://example.com/docs/"><img src="pics/a.png"/></doc>
return resolve-uri($doc/img/@src, base-uri($doc/img))
```

sxml prints:

```text
"http://example.com/docs/pics/a.png"
```

### A parentless attribute or text node has none

```xquery
base-uri(attribute id { 1 }), base-uri(text { "x" })
```

sxml prints:

```text

```

```xquery
base-uri(1)
```

raises `err:XPTY0004`.

## Notes

- An element or document built in a query, with no `xml:base`, takes the query's static base URI, which is the working directory unless the query declares one with `declare base-uri`.

## Conformance

- **W3C QT4 test suite** (`fn-base-uri`): 82 passed, 0 failed, 0 errors, 1 not run

## See also

[fn:resolve-uri](/reference/fn/resolve-uri), [fn:document-uri](/reference/fn/document-uri), [fn:static-base-uri](/reference/fn/static-base-uri)
