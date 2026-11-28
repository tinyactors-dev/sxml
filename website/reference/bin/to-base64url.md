---
title: bin:to-base64url
outline: [2, 3]
---

# bin:to-base64url

<span class="ref-badge ref-complete">Complete</span>

Returns a binary value as Base64url text: Base64 with `-` and `_` in place of `+` and `/`, and with no `=` padding.

- **Specification:** [EXPath Binary Module 4.0, Defining constants and conversions](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-to-base64url)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:to-base64url($value as (xs:hexBinary | xs:base64Binary)?) as xs:string?
```

## When to use it

Use it for tokens and identifiers that go into URLs, file names or JSON Web Tokens, where `+`, `/` and `=` would need escaping. For plain Base64, `string(xs:base64Binary($value))` is enough.

## Examples

### Base64 and Base64url side by side

```xquery
string(bin:hex("FBFF")), bin:to-base64url(bin:hex("FBFF"))
```

sxml prints:

```text
"+/8="
"-_8"
```

### A JWT segment

```xquery
bin:to-base64url(bin:encode-string('{"alg":"HS256"}'))
```

sxml prints:

```text
"eyJhbGciOiJIUzI1NiJ9"
```

## Notes

- The empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`bin-to-base64url`): 10 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[bin:from-base64url](/reference/bin/from-base64url), [bin:encode-string](/reference/bin/encode-string)
