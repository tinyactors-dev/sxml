---
title: "xsl:matching-substring"
---

[See it in the `xsl:analyze-string` example](/reference/xslt-reference/analyze-string#try-it).

# xsl:matching-substring

Process each regular-expression match within xsl:analyze-string. Use regex-group() to read captured groups.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:analyze-string`](/reference/xslt-reference/analyze-string)

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-matching-substring)

[Back to the XSLT language reference](/reference/xslt-reference/)
