---
title: "xsl:override"
---

# xsl:override

Supply replacement implementations for components in a used package, subject to the original component’s visibility and override rules.

## Attributes

The element has no element-specific attributes in the catalog.

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:use-package`](/reference/xslt-reference/use-package)

## Child content

```text
(xsl:template | xsl:function | xsl:variable | xsl:param | xsl:attribute-set)*
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-override)

[Back to the XSLT language reference](/reference/xslt-reference/)
