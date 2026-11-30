---
title: "xsl:fork"
---

# xsl:fork

Evaluate several branches under one fork, with streamability rules for coordinated access to streamed input. The output follows the specified branch order.

## Attributes

The element has no element-specific attributes in the catalog.

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
(xsl:fallback*, ((xsl:sequence, xsl:fallback*)* | (xsl:for-each-group, xsl:fallback*)))
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-fork)

[Back to the XSLT language reference](/reference/xslt-reference/)
