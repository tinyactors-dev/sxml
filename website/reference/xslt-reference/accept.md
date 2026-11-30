---
title: "xsl:accept"
---

# xsl:accept

Control which components of a used package enter the using package, and with what visibility.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `component` | `template \| function \| attribute-set \| variable \| mode \| item-type \| record-type \| *` | Yes | — |
| `names` | `tokens` | Yes | — |
| `visibility` | `public \| private \| final \| abstract \| hidden` | Yes | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:use-package`](/reference/xslt-reference/use-package)

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-accept)

[Back to the XSLT language reference](/reference/xslt-reference/)
