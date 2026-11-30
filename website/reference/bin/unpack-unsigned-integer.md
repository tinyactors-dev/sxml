---
title: bin:unpack-unsigned-integer
outline: [2, 3]
---

# bin:unpack-unsigned-integer

<span class="ref-badge ref-complete">Complete</span>

Reads an unsigned integer from a given number of octets at a zero-based offset, big-endian unless you ask for little-endian.

- **Specification:** [EXPath Binary Module 4.0, Packing and unpacking of encoded numeric values](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-unpack-unsigned-integer)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:unpack-unsigned-integer(
  $value as (xs:hexBinary | xs:base64Binary),
  $offset as xs:integer,
  $size as xs:integer,
  $order as enum('least-significant-first', 'little-endian', 'LE', 'most-significant-first', 'big-endian', 'BE')? := 'most-significant-first'
) as xs:integer
```

## When to use it

Use it for lengths, counts, checksums and other fields that are never negative. For signed fields, use `bin:unpack-integer`.

## Examples

### Signed and unsigned readings of the same octets

```xquery
bin:unpack-integer(bin:hex("FFFF"), 0, 2), bin:unpack-unsigned-integer(bin:hex("FFFF"), 0, 2)
```

sxml prints:

```text
-1
65535
```

### A little-endian 32-bit field at offset 1

```xquery
bin:unpack-unsigned-integer(bin:hex("00 78563412"), 1, 4, "LE")
```

sxml prints:

```text
305419896
```

### Wider than 64 bits

```xquery
bin:unpack-unsigned-integer(bin:hex("FFFFFFFFFFFFFFFFFF"), 0, 9)
```

sxml prints:

```text
4722366482869645213695
```

## Notes

- sxml's integers have no fixed size, so any `$size` works: `integer-too-large` is never raised.

## Conformance

- **W3C QT4 test suite** (`bin-unpack-unsigned-integer`): 33 passed, 0 failed, 0 errors, 2 wrong error codes, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 1 not run here

::: info An example of the specification that is wrong
```xquery
bin:unpack-integer(bin:hex('FEFF'), 0, 2, "LE")
```

The example calls bin:unpack-integer, not bin:unpack-unsigned-integer, and expects 65279, the big-endian reading of FEFF. Little-endian FEFF is -2 signed (bin:unpack-integer) and 65534 unsigned (EXPath Binary 4.0, 6.2).
:::

## See also

[bin:unpack-integer](/reference/bin/unpack-integer), [bin:pack-integer](/reference/bin/pack-integer)
