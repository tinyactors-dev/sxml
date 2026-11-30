---
title: "xsl:global-context-item"
---

# xsl:global-context-item

Declare whether the stylesheet needs an initial global context item, along with its type when specified.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `as` | `item-type` | — | — |
| `use` | `required \| optional \| absent` | — | `'optional'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-global-context-item)

[Back to the XSLT language reference](/reference/xslt-reference/)
