---
title: "xsl:accumulator"
---

# xsl:accumulator

Declare a value computed as document traversal proceeds. Use it for running counts or context derived from earlier nodes.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | Yes | — |
| `initial-value` | `expression` | Yes | — |
| `as` | `sequence-type` | — | `'item()*'` |
| `streamable` | `boolean` | — | `'no'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
xsl:accumulator-rule+
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-accumulator)

[Back to the XSLT language reference](/reference/xslt-reference/)
