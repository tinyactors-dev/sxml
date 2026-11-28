---
title: exi:parse
outline: [2, 3]
---

# exi:parse

<span class="ref-badge ref-complete">Complete</span>

Decodes an EXI stream, the W3C's compact binary form of XML, into a document node.

- **Defined by:** [sxml: compact XML with EXI](https://sxml.tinyactors.dev/book/exi.html) (an sxml extension)
- **Namespace:** `urn:sxml:exi`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
exi:parse($stream as xs:base64Binary?, $options as map(*)?) as document-node()?
```

## When to use it

Use it to read EXI data inside a query or stylesheet, for example a file loaded with `file:read-binary` or a stream made by `exi:serialize`. When the stream's header does not carry its options, pass the ones it was written with in the `options` entry, the EXI options document (a `header` element in `http://www.w3.org/2009/exi`).

## Examples

### A round trip

```xquery
exi:parse(exi:serialize(<order id="A-1"><total>9.50</total></order>))
```

sxml prints:

```text
<order id="A-1"><total>9.50</total></order>
```

### Decoding with the options the stream was written with

```xquery
let $options := <header xmlns="http://www.w3.org/2009/exi">
  <lesscommon><preserve><comments/></preserve></lesscommon>
</header>
let $stream := exi:serialize(<order><!-- rush --></order>, { "options": $options })
return exi:parse($stream, { "options": $options })
```

sxml prints:

```text
<order><!-- rush --></order>
```

### Octets that are not EXI

```xquery
exi:parse(bin:hex("00"))
```

raises `err:malformed`.

## Notes

- Decoding with other options than the encoder used gives an error or a different document, not a warning: EXI streams do not describe themselves unless they include their options.
- Without the `prefixes` preserve option the names keep their namespaces but not their prefixes, so the decoder makes up `ns0`, `ns1`. The empty sequence gives the empty sequence.

## Conformance


## See also

[exi:serialize](/reference/exi/serialize), [fn:parse-xml](/reference/fn/parse-xml), [file:read-binary](/reference/file/read-binary)
