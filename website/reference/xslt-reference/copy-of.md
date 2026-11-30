---
title: "xsl:copy-of"
---

# xsl:copy-of

Deep-copy selected nodes, including their descendants. Use it when an input subtree should pass into the result as a copy.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | Yes | — |
| `copy-accumulators` | `boolean` | — | `'no'` |
| `copy-namespaces` | `boolean` | — | `'yes'` |
| `type` | `eqname` | — | — |
| `validation` | `strict \| lax \| preserve \| strip` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-copy-of)

[Back to the XSLT language reference](/reference/xslt-reference/)
