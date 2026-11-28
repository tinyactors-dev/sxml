---
title: fn:decode-from-uri
outline: [2, 3]
---

# fn:decode-from-uri

<span class="ref-badge ref-complete">Complete</span>

Replaces the `%XX` escapes in a string with the characters they encode, reading the escaped bytes as UTF-8; the inverse of `encode-for-uri`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing URIs](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-decode-from-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:decode-from-uri($value as xs:string?) as xs:string
```

## When to use it

Use it on a path segment or a query value taken from a URI. To read all the parts of a URI at once, decoded, `parse-uri` is simpler: its `path-segments` and `query-parameters` are decoded already.

## Examples

```xquery
decode-from-uri("caf%C3%A9%20au%20lait")
```

sxml prints:

```text
"café au lait"
```

### A plus sign stays a plus sign

```xquery
decode-from-uri("a+b"), decode-from-uri(translate("a+b", "+", " "))
```

sxml prints:

```text
"a+b"
"a b"
```

### Broken escapes become U+FFFD, not an error

```xquery
decode-from-uri("100%"), decode-from-uri("%FF")
```

sxml prints:

```text
"100�"
"�"
```

## Notes

- HTML forms encode spaces as `+`; this function does not decode that. Translate `+` to a space first, as in the example, or use `parse-uri`, whose `query-parameters` apply form decoding.
- The empty sequence gives the empty string.

## Conformance

- **W3C QT4 test suite** (`fn-decode-from-uri`): 29 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:encode-for-uri](/reference/fn/encode-for-uri), [fn:parse-uri](/reference/fn/parse-uri), [fn:iri-to-uri](/reference/fn/iri-to-uri)
