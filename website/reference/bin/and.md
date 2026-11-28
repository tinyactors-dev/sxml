---
title: bin:and
outline: [2, 3]
---

# bin:and

<span class="ref-badge ref-complete">Complete</span>

Returns the bitwise AND of two binary values of the same length: a bit is set in the result only when it is set in both arguments.

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-and)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:and(
  $value1 as (xs:hexBinary | xs:base64Binary)?,
  $value2 as (xs:hexBinary | xs:base64Binary)?
) as xs:base64Binary?
```

## When to use it

Use it to mask: keep the bits a mask selects and clear the rest, as in extracting a network address from an IPv4 address and its netmask. To test a single bit, `bin:is-bit-set` is simpler.

## Examples

### 192.168.10.23 masked with 255.255.255.0

```xquery
bin:to-octets(bin:and(bin:from-octets((192, 168, 10, 23)), bin:from-octets((255, 255, 255, 0))))
```

sxml prints:

```text
192
168
10
0
```

### The lengths must match

```xquery
bin:and(bin:hex("C0A80A17"), bin:hex("FFFF"))
```

raises `err:differing-length-arguments`.

## Notes

- If either argument is the empty sequence, the result is the empty sequence.

## Conformance

- **W3C QT4 test suite** (`bin-and`): 11 passed, 0 failed, 0 errors, 0 not run

## See also

[bin:or](/reference/bin/or), [bin:xor](/reference/bin/xor), [bin:not](/reference/bin/not), [bin:is-bit-set](/reference/bin/is-bit-set)
