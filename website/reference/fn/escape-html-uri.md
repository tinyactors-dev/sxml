---
title: fn:escape-html-uri
outline: [2, 3]
---

# fn:escape-html-uri

<span class="ref-badge ref-complete">Complete</span>

Percent-encodes, as UTF-8, every character outside printable ASCII and leaves everything else alone, spaces included, as HTML browsers do with URI attributes.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing URIs](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-escape-html-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:escape-html-uri($value as xs:string?) as xs:string
```

## When to use it

Use it when writing `href` and `src` attributes for HTML, where non-ASCII characters must be escaped but the rest of the URI, even a `javascript:` one, must stay as written. For a URI that must be strictly valid, use `iri-to-uri`, which also encodes spaces and `<`, `>`.

## Examples

### Only non-ASCII characters change

```xquery
escape-html-uri("https://example.org/Los Angeles/~bébé")
```

sxml prints:

```text
"https://example.org/Los Angeles/~b%C3%A9b%C3%A9"
```

### Compared with iri-to-uri

```xquery
escape-html-uri("/a b/é"), iri-to-uri("/a b/é")
```

sxml prints:

```text
"/a b/%C3%A9"
"/a%20b/%C3%A9"
```

## Notes

- The HTML output method applies this escaping to URI attributes itself, so you rarely need to call it when serializing HTML.

## Conformance

- **W3C QT4 test suite** (`fn-escape-html-uri`): 34 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:iri-to-uri](/reference/fn/iri-to-uri), [fn:encode-for-uri](/reference/fn/encode-for-uri)
