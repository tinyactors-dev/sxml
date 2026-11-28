---
title: bin:join
outline: [2, 3]
---

# bin:join

<span class="ref-badge ref-complete">Complete</span>

Concatenates a sequence of binary values, in order, into one.

- **Specification:** [EXPath Binary Module 4.0, Basic operations](https://qt4cg.org/specifications/expath-binary-40/Overview.html#func-bin-join)
- **Namespace:** `http://expath.org/ns/binary`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
bin:join($values as (xs:hexBinary | xs:base64Binary)*) as xs:base64Binary
```

## When to use it

Use it to assemble a binary record from its fields, for example a header made with `bin:pack-integer` and a body made with `bin:encode-string`.

## Examples

```xquery
xs:hexBinary(bin:join((bin:hex("0000"), bin:hex("FFFF"), bin:hex("0000"))))
```

sxml prints:

```text
xs:hexBinary("0000FFFF0000")
```

### A length-prefixed string

```xquery
let $body := bin:encode-string("hello")
return xs:hexBinary(bin:join((bin:pack-integer(bin:length($body), 2), $body)))
```

sxml prints:

```text
xs:hexBinary("000568656C6C6F")
```

## Notes

- The empty sequence gives an empty binary value. `xs:hexBinary` and `xs:base64Binary` values can be mixed; the result is an `xs:base64Binary`.

## Conformance

- **W3C QT4 test suite** (`bin-join`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[bin:part](/reference/bin/part), [bin:insert-before](/reference/bin/insert-before), [bin:pack-integer](/reference/bin/pack-integer)
