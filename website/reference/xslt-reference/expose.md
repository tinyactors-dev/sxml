---
title: "xsl:expose"
---

# xsl:expose

Set the visibility of components that a package makes available to its users. Select components by kind and name.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `component` | `template \| function \| attribute-set \| variable \| mode \| item-type \| record-type \| *` | Yes | — |
| `names` | `tokens` | Yes | — |
| `visibility` | `public \| private \| final \| abstract` | Yes | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package)

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-expose)

[Back to the XSLT language reference](/reference/xslt-reference/)
