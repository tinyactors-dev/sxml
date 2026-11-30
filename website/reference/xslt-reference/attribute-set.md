---
title: "xsl:attribute-set"
---

# xsl:attribute-set

Define reusable attribute construction for result elements. Apply the set where several elements share attributes or styling hooks.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | Yes | — |
| `use-attribute-sets` | `eqnames` | — | `''` |
| `visibility` | `public \| private \| final \| abstract` | — | `'private'` |
| `streamable` | `boolean` | — | `'no'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform), [`xsl:override`](/reference/xslt-reference/override)

## Child content

```text
xsl:attribute*
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-attribute-set)

[Back to the XSLT language reference](/reference/xslt-reference/)
