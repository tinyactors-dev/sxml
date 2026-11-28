---
title: exi:serialize
outline: [2, 3]
---

# exi:serialize

<span class="ref-badge ref-complete">Complete</span>

Encodes a document or element as an EXI stream, the W3C's compact binary form of XML, and returns its octets as an `xs:base64Binary`.

- **Defined by:** [sxml: compact XML with EXI](https://sxml.tinyactors.dev/book/exi.html) (an sxml extension)
- **Namespace:** `urn:sxml:exi`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
exi:serialize($input as item()*, $options as map(*)?) as xs:base64Binary
```

## When to use it

Use it to store or send XML where size or parsing speed matters; the receiver reads the stream with `exi:parse` or any EXI decoder. The stream's options (what it keeps, its alignment, compression) go in the `options` entry as an EXI options document, the `header` element in `http://www.w3.org/2009/exi`, and the decoder needs the same ones unless `include-options` writes them into the stream.

## Examples

### A round trip

```xquery
exi:serialize(<order id="A-1"><total>9.50</total></order>) => exi:parse()
```

sxml prints:

```text
<order id="A-1"><total>9.50</total></order>
```

### Smaller than the text

```xquery
let $orders := <orders>{ (1 to 50) ! <order id="{.}" status="paid"/> }</orders>
return (string-length(serialize($orders)), bin:length(exi:serialize($orders)))
```

sxml prints:

```text
1508
273
```

### Keeping comments, with the options in the stream

```xquery
let $options := <header xmlns="http://www.w3.org/2009/exi">
  <lesscommon><preserve><comments/></preserve></lesscommon>
</header>
return exi:serialize(<order><!-- rush --></order>, { "options": $options, "include-options": true() })
  => exi:parse()
```

sxml prints:

```text
<order><!-- rush --></order>
```

### Canonical EXI: one stream for one document

```xquery
exi:serialize(<a x="1" y="2"/>, { "canonical": true() })
  eq exi:serialize(<a y="2" x="1"/>, { "canonical": true() })
```

sxml prints:

```text
true()
```

## Notes

- By default a stream keeps elements, attributes and text, and drops comments, processing instructions, the document type and namespace prefixes; preserve them through the options document when they matter.
- The other options are `include-cookie`, `include-options`, `include-schema-id`, `canonical`, `omit-options-document`, `utc-time` and `self-contained-elements`. A map, a function or an attribute node raises `SENR0001`; an atomic value, the empty sequence or more than one element raises `unrepresentable`, since a stream holds one element. In a stylesheet, declare `xmlns:exi="urn:sxml:exi"`.

## Conformance


## See also

[exi:parse](/reference/exi/parse), [fn:serialize](/reference/fn/serialize), [bin:length](/reference/bin/length)
