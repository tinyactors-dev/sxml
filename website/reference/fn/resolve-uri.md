---
title: fn:resolve-uri
outline: [2, 3]
---

# fn:resolve-uri

<span class="ref-badge ref-complete">Complete</span>

Resolves a relative URI reference against a base URI, as a browser resolves a link, and returns the absolute result as an `xs:anyURI`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing URIs](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-resolve-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:resolve-uri($href as xs:string?, $base as xs:string? := ()) as xs:anyURI?
```

## When to use it

Use it to turn links in a document into absolute URIs, for example `resolve-uri(@href, base-uri(.))`. With one argument, the base is the static base URI of the query or stylesheet, which depends on where it is run from.

## Examples

### A sibling, a parent and the root

```xquery
resolve-uri("b.xml", "http://example.org/docs/a.xml"), resolve-uri("../x", "http://example.org/a/b/c"), resolve-uri("/", "http://example.org/a/b")
```

sxml prints:

```text
"http://example.org/docs/b.xml"
"http://example.org/a/x"
"http://example.org/"
```

### An absolute reference is returned as it is

```xquery
resolve-uri("https://other.org/x", "http://example.org/")
```

sxml prints:

```text
"https://other.org/x"
```

### Queries and fragments

```xquery
resolve-uri("?page=2", "http://example.org/list"), resolve-uri("#top", "http://example.org/list")
```

sxml prints:

```text
"http://example.org/list?page=2"
"http://example.org/list#top"
```

### The base must be absolute

```xquery
resolve-uri("x", "relative/")
```

raises `err:FORG0002`.

## Notes

- The last segment of the base is replaced unless it ends with `/`: against `http://example.org/docs`, `a.xml` resolves to `http://example.org/a.xml`, not `.../docs/a.xml`.
- A relative reference given as the empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-resolve-uri`): 49 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:base-uri](/reference/fn/base-uri), [fn:static-base-uri](/reference/fn/static-base-uri), [fn:parse-uri](/reference/fn/parse-uri), [fn:build-uri](/reference/fn/build-uri), [fn:iri-to-uri](/reference/fn/iri-to-uri)
