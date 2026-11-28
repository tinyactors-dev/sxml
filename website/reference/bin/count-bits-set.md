---
title: bin:count-bits-set
outline: [2, 3]
---

# bin:count-bits-set

<span class="ref-badge ref-complete">Complete</span>

Returns how many bits of a binary value are 1, also known as the population count.

- **Specification:** [EXPath Binary Module 4.0, Bitwise operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-count-bits-set)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:count-bits-set($value as (xs:hexBinary | xs:base64Binary)?) as xs:integer?
```

## When to use it

Use it to count the flags set in a bit field, or with `bin:xor` to count how many bits two values of the same length differ in (the Hamming distance).

## Examples

```xquery
bin:count-bits-set(bin:hex("FF_FF_FF_FF"))
```

sxml prints:

```text
32
```

### Hamming distance

```xquery
bin:count-bits-set(bin:xor(bin:hex("1F"), bin:hex("10")))
```

sxml prints:

```text
4
```

## Notes

- An empty binary value gives 0; the empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`bin-count-bits-set`): 11 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[bin:is-bit-set](/reference/bin/is-bit-set), [bin:xor](/reference/bin/xor)
