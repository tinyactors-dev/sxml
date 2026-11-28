---
title: fn:build-uri
outline: [2, 3]
---

# fn:build-uri

<span class="ref-badge ref-complete">Complete</span>

Puts a URI together from a map of its parts, the inverse of `parse-uri`, percent-encoding `path-segments` and `query-parameters` as needed.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Parsing and building URIs](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-build-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:build-uri($parts as fn:uri-structure-record, $options as map(*)? := {}) as xs:string
```

## When to use it

Use it to build links from data without hand-written escaping, or to change one part of an existing URI: parse it, replace the field, build it again.

## Examples

### From parts, with encoding

```xquery
build-uri({ "scheme": "https", "host": "example.org", "path-segments": ("", "shop", "red shoes"), "query-parameters": { "size": "42" } })
```

sxml prints:

```text
"https://example.org/shop/red%20shoes?size=42"
```

### Changing the query of a parsed URI

```xquery
build-uri(map:put(parse-uri("https://example.org/list?page=1"), "query-parameters", { "page": "2" }))
```

sxml prints:

```text
"https://example.org/list?page=2"
```

### Adding a fragment

```xquery
build-uri(map:put(parse-uri("https://example.org/a"), "fragment", "top"))
```

sxml prints:

```text
"https://example.org/a#top"
```

### Dropping a default port

```xquery
build-uri({ "scheme": "https", "host": "example.org", "port": 443, "path": "/" }, { "omit-default-ports": true() })
```

sxml prints:

```text
"https://example.org/"
```

## Notes

- `path-segments` wins over `path`, and `query-parameters` over `query`. A map from `parse-uri` has both, so replacing only `path` or `query` changes nothing: `build-uri(map:put(parse-uri("https://example.org/a"), "path", "/b"))` is still `"https://example.org/a"`. Replace the segments or parameters, or remove them with `map:remove`.
- A `path` given as a string is used as it is, not encoded: a space in it stays a space.

## Conformance

- **W3C QT4 test suite** (`fn-build-uri`): 48 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:parse-uri](/reference/fn/parse-uri), [fn:encode-for-uri](/reference/fn/encode-for-uri), [fn:resolve-uri](/reference/fn/resolve-uri)
