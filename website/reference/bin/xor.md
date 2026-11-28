---
title: bin:xor
outline: [2, 3]
---

# bin:xor

<span class="ref-badge ref-complete">Complete</span>

Returns the bitwise exclusive OR of two binary values of the same length: a bit is set in the result when the arguments differ there.

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-xor)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:xor(
  $value1 as (xs:hexBinary | xs:base64Binary)?,
  $value2 as (xs:hexBinary | xs:base64Binary)?
) as xs:base64Binary?
```

## When to use it

Use it to toggle bits, to compare two values bit by bit, or to apply and remove a key: XOR with the same key twice gives the original back. `bin:count-bits-set(bin:xor($a, $b))` is the Hamming distance.

## Examples

```xquery
xs:hexBinary(bin:xor(bin:hex("FF00"), bin:hex("0F0F")))
```

sxml prints:

```text
xs:hexBinary("F00F")
```

### Applying a key twice

```xquery
let $key := bin:hex("123456")
return xs:hexBinary(bin:xor(bin:xor(bin:hex("C0FFEE"), $key), $key))
```

sxml prints:

```text
xs:hexBinary("C0FFEE")
```

```xquery
bin:xor(bin:hex("11"), bin:hex("1122"))
```

raises `err:differing-length-arguments`.

## Notes

- If either argument is the empty sequence, the result is the empty sequence.

## Conformance

- **W3C QT4 test suite** (`bin-xor`): 12 passed, 0 failed, 0 errors, 0 not run

## See also

[bin:or](/reference/bin/or), [bin:and](/reference/bin/and), [bin:not](/reference/bin/not), [bin:count-bits-set](/reference/bin/count-bits-set)
