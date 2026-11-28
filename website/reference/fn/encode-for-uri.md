---
title: fn:encode-for-uri
outline: [2, 3]
---

# fn:encode-for-uri

<span class="ref-badge ref-complete">Complete</span>

Percent-encodes every character of a string except letters, digits and `-_.~`, so that the string can be put safely into one path segment or one query value of a URI.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing URIs](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-encode-for-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:encode-for-uri($value as xs:string?) as xs:string
```

## When to use it

Apply it to each piece of data you insert into a URI, never to the whole URI: it encodes `/`, `?`, `&` and `:` as well. To clean up a URI that is already put together, use `iri-to-uri`; to build one from parts, `build-uri`.

## Examples

### Encoding a search term for a query string

```xquery
"https://example.org/search?q=" || encode-for-uri(`fish & chips`)
```

sxml prints:

```text
"https://example.org/search?q=fish%20%26%20chips"
```

### Delimiters and non-ASCII characters are encoded, as UTF-8

```xquery
encode-for-uri("a b/c?d=é")
```

sxml prints:

```text
"a%20b%2Fc%3Fd%3D%C3%A9"
```

### Not for whole URIs

```xquery
encode-for-uri("http://example.org/")
```

sxml prints:

```text
"http%3A%2F%2Fexample.org%2F"
```

## Notes

- Encoding twice encodes the `%` again: `encode-for-uri("100%25")` is `"100%2525"`. Encode raw data once; `decode-from-uri` reverses it.
- A space becomes `%20`, not `+`. The empty sequence gives the empty string.

## Conformance

- **W3C QT4 test suite** (`fn-encode-for-uri`): 29 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:decode-from-uri](/reference/fn/decode-from-uri), [fn:iri-to-uri](/reference/fn/iri-to-uri), [fn:escape-html-uri](/reference/fn/escape-html-uri), [fn:build-uri](/reference/fn/build-uri)
