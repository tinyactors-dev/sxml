---
title: "xsl:result-document"
---

# xsl:result-document

Write a secondary result with its own destination and serialization settings. Destination handling is provided by the host.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `format` | `AVT of eqname` | — | — |
| `href` | `AVT of uri` | — | — |
| `select` | `expression` | — | — |
| `validation` | `strict \| lax \| preserve \| strip` | — | — |
| `type` | `eqname` | — | — |
| `method` | `AVT of xml \| html \| xhtml \| text \| json \| csv \| adaptive \| eqname` | — | — |
| `allow-duplicate-names` | `AVT of boolean` | — | — |
| `build-tree` | `AVT of boolean` | — | — |
| `byte-order-mark` | `AVT of boolean` | — | — |
| `canonical` | `AVT of boolean` | — | — |
| `cdata-section-elements` | `AVT of eqnames` | — | — |
| `csv-header` | `AVT of boolean` | — | — |
| `csv-quote-character` | `AVT of string` | — | — |
| `csv-separator` | `AVT of string` | — | — |
| `doctype-public` | `AVT of string` | — | — |
| `doctype-system` | `AVT of string` | — | — |
| `encoding` | `AVT of string` | — | — |
| `escape-solidus` | `AVT of boolean` | — | — |
| `escape-uri-attributes` | `AVT of boolean` | — | — |
| `html-version` | `AVT of decimal` | — | — |
| `include-content-type` | `AVT of boolean` | — | — |
| `indent` | `AVT of boolean` | — | — |
| `indent-attributes` | `AVT of boolean` | — | — |
| `indent-unit` | `AVT of string` | — | — |
| `item-separator` | `AVT of string` | — | — |
| `json-lines` | `AVT of boolean` | — | — |
| `json-node-output-method` | `AVT of xml \| html \| xhtml \| text \| eqname` | — | — |
| `line-ending` | `AVT of string` | — | — |
| `media-type` | `AVT of string` | — | — |
| `normalization-form` | `AVT of NFC \| NFD \| NFKC \| NFKD \| fully-normalized \| none \| nmtoken` | — | — |
| `omit-xml-declaration` | `AVT of boolean` | — | — |
| `parameter-document` | `AVT of uri` | — | — |
| `standalone` | `AVT of boolean \| omit` | — | — |
| `suppress-indentation` | `AVT of eqnames` | — | — |
| `undeclare-prefixes` | `AVT of boolean` | — | — |
| `use-character-maps` | `eqnames` | — | — |
| `output-version` | `AVT of nmtoken` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-result-document)

[Back to the XSLT language reference](/reference/xslt-reference/)
