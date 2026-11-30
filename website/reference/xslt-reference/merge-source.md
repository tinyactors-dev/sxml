---
title: "xsl:merge-source"
---

# xsl:merge-source

Define an input to a merge. Provide the items and their merge keys in sorted order, or request sorting where supported.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `ncname` | — | — |
| `for-each-item` | `expression` | — | — |
| `for-each-source` | `expression` | — | — |
| `select` | `expression` | Yes | — |
| `streamable` | `boolean` | — | — |
| `use-accumulators` | `tokens` | — | `''` |
| `sort-before-merge` | `boolean` | — | `'no'` |
| `validation` | `strict \| lax \| preserve \| strip` | — | — |
| `type` | `eqname` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:merge`](/reference/xslt-reference/merge)

## Child content

```text
xsl:merge-key+
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-merge-source)

[Back to the XSLT language reference](/reference/xslt-reference/)
