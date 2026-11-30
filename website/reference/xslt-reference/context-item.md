---
title: "xsl:context-item"
---

# xsl:context-item

Declare focus requirements for a template. Require, allow, or prohibit a context item and optionally constrain its type.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `as` | `item-type` | — | — |
| `use` | `required \| optional \| absent` | — | `'optional'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:template`](/reference/xslt-reference/template)

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-context-item)

[Back to the XSLT language reference](/reference/xslt-reference/)
