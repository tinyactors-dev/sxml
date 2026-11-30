---
title: "xsl:with-param"
---

[See it in the `xsl:call-template` example](/reference/xslt-reference/call-template#try-it).

# xsl:with-param

Supply a parameter to the surrounding template invocation or iteration step. The receiving declaration determines how the value is used.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | Yes | — |
| `select` | `expression` | — | — |
| `as` | `sequence-type` | — | — |
| `tunnel` | `boolean` | — | `'no'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:apply-templates`](/reference/xslt-reference/apply-templates), [`xsl:apply-imports`](/reference/xslt-reference/apply-imports), [`xsl:call-template`](/reference/xslt-reference/call-template), [`xsl:evaluate`](/reference/xslt-reference/evaluate), [`xsl:next-match`](/reference/xslt-reference/next-match), [`xsl:next-iteration`](/reference/xslt-reference/next-iteration)

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-with-param)

[Back to the XSLT language reference](/reference/xslt-reference/)
