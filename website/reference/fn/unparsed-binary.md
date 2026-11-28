---
title: fn:unparsed-binary
outline: [2, 3]
---

# fn:unparsed-binary

<span class="ref-badge ref-complete">Complete</span>

Reads a resource at a URI and returns its bytes, unchanged, as one `xs:base64Binary` item.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unparsed-binary)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:unparsed-binary($source as xs:string?) as xs:base64Binary?
```

## When to use it

Use it for images, archives or any file whose bytes matter: embed it as base64, take its hash, or take it apart with the `bin:` functions. For text, `unparsed-text` decodes the bytes for you.

## Examples

### The bytes as base64 and as hex

```xquery
file:write-binary("logo.bin", xs:hexBinary("89504E47")),
unparsed-binary("logo.bin"), xs:hexBinary(unparsed-binary("logo.bin"))
```

sxml prints:

```text
xs:base64Binary("iVBORw==")
xs:hexBinary("89504E47")
```

### Reading a field with bin:

```xquery
file:write-binary("header.bin", xs:hexBinary("0102002A")),
bin:unpack-unsigned-integer(unparsed-binary("header.bin"), 2, 2, "big-endian")
```

sxml prints:

```text
42
```

### A file that is not there

```xquery
unparsed-binary("missing.bin")
```

raises `err:FOUT1170`.

## Notes

- A byte order mark is kept: this is the file's exact content. `unparsed-binary(())` is the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-unparsed-binary`): 21 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:unparsed-text](/reference/fn/unparsed-text), [file:read-binary](/reference/file/read-binary), [bin:length](/reference/bin/length), [bin:part](/reference/bin/part)
