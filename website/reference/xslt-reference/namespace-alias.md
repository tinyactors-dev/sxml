---
title: "xsl:namespace-alias"
---

# xsl:namespace-alias

Remap a namespace used in literal result elements to the desired result namespace. This lets a stylesheet generate another stylesheet or another reserved vocabulary.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `stylesheet-prefix` | `prefix \| #default` | Yes | — |
| `result-prefix` | `prefix \| #default` | Yes | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-namespace-alias)

[Back to the XSLT language reference](/reference/xslt-reference/)
