---
title: fn:parse-uri
outline: [2, 3]
---

# fn:parse-uri

<span class="ref-badge ref-complete">Complete</span>

Splits a URI, or a file name, into a map of its parts: `scheme`, `host`, `port`, `path`, `query`, `fragment`, and decoded `path-segments` and `query-parameters`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Parsing and building URIs](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-uri($value as xs:string?, $options as map(*)? := {}) as fn:uri-structure-record?
```

## When to use it

Use it instead of regular expressions to read the parts of a URI, for example a query parameter of a link. To change a part and put the URI together again, modify the map and pass it to `build-uri`.

## Examples

### Host, port and path

```xquery
let $u := parse-uri("https://ann@example.org:8443/shop/cart#top") return ($u?scheme, $u?userinfo, $u?host, $u?port, $u?path, $u?fragment)
```

sxml prints:

```text
"https"
"ann"
"example.org"
8443
"/shop/cart"
"top"
```

### Query parameters, decoded; a repeated key keeps every value

```xquery
parse-uri(`https://example.org/search?q=fish+%26+chips&tag=a&tag=b`)?query-parameters
```

sxml prints:

```text
{"q":"fish & chips","tag":("a","b")}
```

### Path segments, decoded

```xquery
parse-uri("https://example.org/docs/my%20file.xml")?path-segments
```

sxml prints:

```text
""
"docs"
"my file.xml"
```

### A Windows file name becomes a file: URI

```xquery
parse-uri("C:\Users\ann\a.xml") ! (?scheme, ?filepath)
```

sxml prints:

```text
"file"
"C:/Users/ann/a.xml"
```

## Notes

- Every field is present in the map; the parts the URI lacks are the empty sequence. `absolute` is true only for a hierarchical URI with a scheme and no fragment (so not for `mailto:`), and is otherwise the empty sequence, not false.
- `path-segments` starts with an empty string when the path starts with `/`, so `string-join($segments, "/")` gives the path back, but decoded: `/docs/my file.xml` where `path` is `/docs/my%20file.xml`.

## Conformance

- **W3C QT4 test suite** (`fn-parse-uri`): 74 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 10 passed, 0 failed, 0 not run here

## See also

[fn:build-uri](/reference/fn/build-uri), [fn:resolve-uri](/reference/fn/resolve-uri), [fn:decode-from-uri](/reference/fn/decode-from-uri), [fn:encode-for-uri](/reference/fn/encode-for-uri)
