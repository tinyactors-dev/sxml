---
title: "xsl:copy"
---

# xsl:copy

Shallow-copy the selected item or context item. For an element, use the body to decide which attributes and children to add.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | — | — |
| `copy-namespaces` | `boolean` | — | `'yes'` |
| `inherit-namespaces` | `boolean` | — | `'yes'` |
| `use-attribute-sets` | `eqnames` | — | `''` |
| `type` | `eqname` | — | — |
| `validation` | `strict \| lax \| preserve \| strip` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-copy)

[Back to the XSLT language reference](/reference/xslt-reference/)
