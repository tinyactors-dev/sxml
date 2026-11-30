---
title: "xsl:include"
---

# xsl:include

Assemble modules at the same import precedence. Use this to split one stylesheet across files when the declarations should behave as if they were in the same module.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `href` | `uri` | Yes | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-include)

[Back to the XSLT language reference](/reference/xslt-reference/)
