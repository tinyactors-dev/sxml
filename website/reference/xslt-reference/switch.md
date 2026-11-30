---
title: "xsl:switch"
---

# xsl:switch

Dispatch on an operand and compare it with candidate values in its branches. Use choose when you need unrelated boolean tests instead.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | Yes | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
(xsl:when+, xsl:otherwise?, xsl:fallback*)
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-switch)

[Back to the XSLT language reference](/reference/xslt-reference/)
