---
title: "xsl:next-match"
---

# xsl:next-match

Process the current item with a lower-ranked matching rule, considering import precedence and priority. Useful when several rules match the same item.

## Attributes

The element has no element-specific attributes in the catalog.

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
(xsl:with-param | xsl:fallback)*
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-next-match)

[Back to the XSLT language reference](/reference/xslt-reference/)
