---
title: fn:hash
outline: [2, 3]
---

# fn:hash

<span class="ref-badge ref-complete">Complete</span>

Computes a digest or checksum of a string (as UTF-8) or of binary data, with MD5 by default or SHA-1, SHA-256, BLAKE3 or CRC-32, and returns it as `xs:hexBinary`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-hash)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:hash(
  $value as (xs:string | xs:hexBinary | xs:base64Binary)?,
  $algorithm as xs:string? := "MD5",
  $options as map(*)? := {}
) as xs:hexBinary?
```

## When to use it

Use it for checksums, cache keys and detecting changed content, for example to compare a document's serialization with a stored digest. For anything security-related choose SHA-256 or BLAKE3; MD5 and SHA-1 are broken, and CRC-32 is only an error check.

## Examples

### MD5 by default, other algorithms by name

```xquery
hash("abc"), hash("abc", "SHA-256")
```

sxml prints:

```text
xs:hexBinary("900150983CD24FB0D6963F7D28E17F72")
xs:hexBinary("BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD")
```

### Lower-case hex, or base64

```xquery
hash("abc", "sha-1") => string() => lower-case(),
hash("abc", "SHA-256") => xs:base64Binary() => string()
```

sxml prints:

```text
"a9993e364706816aba3e25717850c26c9cd0d89d"
"ungWv48Bz+pBQUDeXa4iI7ADYaOWF3qctBD/YfIAFa0="
```

### A CRC-32 checksum

```xquery
hash("abc", "CRC-32")
```

sxml prints:

```text
xs:hexBinary("352441C2")
```

### An unsupported algorithm

```xquery
hash("abc", "SHA-512")
```

raises `err:FOHA0001`.

## Notes

- The algorithm name is case-insensitive. sxml supports exactly the five the specification requires: MD5, SHA-1, SHA-256, BLAKE3 and CRC-32.
- A node is atomized to its string value, so markup is not hashed: to hash a document as XML, hash `serialize($doc)`. The empty sequence gives the empty sequence, while `hash("")` is the digest of no bytes.

## Conformance

- **W3C QT4 test suite** (`fn-hash`): 54 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 14 passed, 0 failed, 0 not run here

## See also

[fn:serialize](/reference/fn/serialize), [fn:string](/reference/fn/string), [bin:encode-string](/reference/bin/encode-string)
