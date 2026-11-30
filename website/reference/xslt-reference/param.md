---
title: "xsl:param"
---

[See it in the `xsl:call-template` example](/reference/xslt-reference/call-template#try-it).

# xsl:param

Declare an input to a stylesheet, a template, an iteration, or a function, according to where it appears. Supply a default where that context allows one.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | Yes | — |
| `select` | `expression` | — | — |
| `as` | `sequence-type` | — | — |
| `required` | `boolean` | — | — |
| `tunnel` | `boolean` | — | `'no'` |
| `static` | `boolean` | — | `'no'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform), [`xsl:override`](/reference/xslt-reference/override), [`xsl:function`](/reference/xslt-reference/function), [`xsl:template`](/reference/xslt-reference/template), [`xsl:iterate`](/reference/xslt-reference/iterate)

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-param)

[Back to the XSLT language reference](/reference/xslt-reference/)
