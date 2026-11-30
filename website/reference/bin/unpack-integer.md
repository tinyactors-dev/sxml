---
title: bin:unpack-integer
outline: [2, 3]
---

# bin:unpack-integer

<span class="ref-badge ref-complete">Complete</span>

Reads a signed two's-complement integer from a given number of octets at a zero-based offset, big-endian unless you ask for little-endian.

- **Specification:** [EXPath Binary Module 4.0, Packing and unpacking of encoded numeric values](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-unpack-integer)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:unpack-integer(
  $value as (xs:hexBinary | xs:base64Binary),
  $offset as xs:integer,
  $size as xs:integer,
  $order as enum('least-significant-first', 'little-endian', 'LE', 'most-significant-first', 'big-endian', 'BE')? := 'most-significant-first'
) as xs:integer
```

## When to use it

Use it for signed fields of a binary format. For a field that is unsigned, such as a length or a CRC, use `bin:unpack-unsigned-integer`: here a set top bit makes the result negative.

## Examples

```xquery
bin:unpack-integer(bin:hex("0100"), 0, 2)
```

sxml prints:

```text
256
```

### The top bit is the sign

```xquery
bin:unpack-integer(bin:hex("FFFF"), 0, 2)
```

sxml prints:

```text
-1
```

### At an offset, little-endian

```xquery
bin:unpack-integer(bin:hex("00 FEFF"), 1, 2, "LE")
```

sxml prints:

```text
-2
```

### The octets must exist

```xquery
bin:unpack-integer(bin:hex("FF"), 0, 2)
```

raises `err:index-out-of-range`.

## Notes

- sxml's integers have no fixed size, so any `$size` works: `integer-too-large` is never raised. A size of 0 gives 0.

## Conformance

- **W3C QT4 test suite** (`bin-unpack-integer`): 34 passed, 0 failed, 0 errors, 2 wrong error codes, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[bin:unpack-unsigned-integer](/reference/bin/unpack-unsigned-integer), [bin:pack-integer](/reference/bin/pack-integer), [bin:part](/reference/bin/part)
