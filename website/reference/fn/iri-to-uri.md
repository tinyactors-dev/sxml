---
title: fn:iri-to-uri
outline: [2, 3]
---

# fn:iri-to-uri

<span class="ref-badge ref-complete">Complete</span>

Turns an IRI into a URI by percent-encoding, as UTF-8, the characters a URI may not contain: non-ASCII and control characters, spaces, and `<>"{}|\^` and backquote. Delimiters and existing `%` escapes are kept.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Processing URIs](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-iri-to-uri)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:iri-to-uri($value as xs:string?) as xs:string
```

## When to use it

Use it on a whole URI or IRI written by a person, such as one with accented letters or spaces in its path, to get a URI that other software accepts. To put data into a URI, encode each piece with `encode-for-uri` instead.

## Examples

### Accents and spaces are encoded, delimiters kept

```xquery
iri-to-uri("https://example.org/Los Angeles/~bébé?q=1#top")
```

sxml prints:

```text
"https://example.org/Los%20Angeles/~b%C3%A9b%C3%A9?q=1#top"
```

### Applying it twice changes nothing more

```xquery
iri-to-uri("a b"), iri-to-uri(iri-to-uri("a b"))
```

sxml prints:

```text
"a%20b"
"a%20b"
```

## Notes

- A `%` is left as it is, since it may start an escape: a file name such as `100%.txt` must have its `%` replaced by `%25` first.
- It does not check that the input is a valid IRI.

## Conformance

- **W3C QT4 test suite** (`fn-iri-to-uri`): 46 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:encode-for-uri](/reference/fn/encode-for-uri), [fn:escape-html-uri](/reference/fn/escape-html-uri), [fn:resolve-uri](/reference/fn/resolve-uri), [fn:parse-uri](/reference/fn/parse-uri)
