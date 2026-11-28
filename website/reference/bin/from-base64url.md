---
title: bin:from-base64url
outline: [2, 3]
---

# bin:from-base64url

<span class="ref-badge ref-complete">Complete</span>

Decodes Base64url text into a binary value. Padding is optional and whitespace is ignored.

- **Specification:** [EXPath Binary Module 4.0, Defining constants and conversions](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-from-base64url)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:from-base64url($value as xs:string?) as xs:base64Binary?
```

## When to use it

Use it to read URL-safe tokens, such as the segments of a JSON Web Token. Text in standard Base64 (with `+` and `/`) is refused: cast it with `xs:base64Binary` instead.

## Examples

### Decoding a JWT header

```xquery
bin:from-base64url("eyJhbGciOiJIUzI1NiJ9") => bin:decode-string() => parse-json()
```

sxml prints:

```text
{"alg":"HS256"}
```

### With or without padding

```xquery
bin:from-base64url("-_8") eq bin:from-base64url("-_8=")
```

sxml prints:

```text
true()
```

### The standard alphabet is refused

```xquery
bin:from-base64url("+/8=")
```

raises `err:conversion-error`.

## Conformance

- **W3C QT4 test suite** (`bin-from-base64url`): 16 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[bin:to-base64url](/reference/bin/to-base64url), [bin:decode-string](/reference/bin/decode-string)
