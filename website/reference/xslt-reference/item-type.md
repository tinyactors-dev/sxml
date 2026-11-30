---
title: "xsl:item-type"
---

# xsl:item-type

Declare a named item type for use in sequence types. Use it to give a reusable name to a type constraint.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | Yes | — |
| `as` | `item-type` | Yes | — |
| `visibility` | `private \| public` | — | `'private'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-item-type)

[Back to the XSLT language reference](/reference/xslt-reference/)
