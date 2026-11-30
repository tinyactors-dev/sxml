---
title: "xsl:output"
---

# xsl:output

Configure serialization, such as XML, HTML, JSON, or text. The declaration controls how result values are written.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | — | — |
| `method` | `xml \| html \| xhtml \| text \| json \| csv \| adaptive \| eqname` | — | — |
| `allow-duplicate-names` | `boolean` | — | — |
| `build-tree` | `boolean` | — | — |
| `byte-order-mark` | `boolean` | — | — |
| `canonical` | `boolean` | — | — |
| `cdata-section-elements` | `eqnames` | — | — |
| `csv-header` | `boolean` | — | — |
| `csv-quote-character` | `string` | — | — |
| `csv-separator` | `string` | — | — |
| `doctype-public` | `string` | — | — |
| `doctype-system` | `string` | — | — |
| `encoding` | `string` | — | — |
| `escape-solidus` | `boolean` | — | — |
| `escape-uri-attributes` | `boolean` | — | — |
| `html-version` | `decimal` | — | — |
| `include-content-type` | `boolean` | — | — |
| `indent` | `boolean` | — | — |
| `indent-attributes` | `boolean` | — | — |
| `indent-unit` | `string` | — | — |
| `item-separator` | `string` | — | — |
| `json-lines` | `boolean` | — | — |
| `json-node-output-method` | `xml \| html \| xhtml \| text \| eqname` | — | — |
| `line-ending` | `string` | — | — |
| `media-type` | `string` | — | — |
| `normalization-form` | `NFC \| NFD \| NFKC \| NFKD \| fully-normalized \| none \| nmtoken` | — | — |
| `omit-xml-declaration` | `boolean` | — | — |
| `parameter-document` | `uri` | — | — |
| `standalone` | `boolean \| omit` | — | — |
| `suppress-indentation` | `eqnames` | — | — |
| `undeclare-prefixes` | `boolean` | — | — |
| `use-character-maps` | `eqnames` | — | — |
| `version` | `nmtoken` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-output)

[Back to the XSLT language reference](/reference/xslt-reference/)
