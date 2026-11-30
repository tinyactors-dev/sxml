---
title: "xsl:record-type"
---

# xsl:record-type

Declare a named record type and describe its fields. A record is a structured map with constraints on field names and values.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | Yes | — |
| `extends` | `eqname` | — | — |
| `visibility` | `private \| public` | — | `'private'` |
| `where` | `expression` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
(xsl:field*)
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-record-type)

[Back to the XSLT language reference](/reference/xslt-reference/)
