---
title: "xsl:source-document"
---

# xsl:source-document

Load a source document and evaluate the body with it as the focus. The host resolves the URI. Streamability depends on the processor and stylesheet.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `href` | `AVT of uri` | Yes | — |
| `streamable` | `boolean` | — | `'no'` |
| `use-accumulators` | `tokens` | — | `''` |
| `validation` | `strict \| lax \| preserve \| strip` | — | — |
| `type` | `eqname` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-source-document)

[Back to the XSLT language reference](/reference/xslt-reference/)
