---
title: "xsl:on-completion"
---

[See it in the `xsl:iterate` example](/reference/xslt-reference/iterate#try-it).

# xsl:on-completion

Produce a final result on normal completion of xsl:iterate. The final parameter values are available here.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:iterate`](/reference/xslt-reference/iterate)

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-on-completion)

[Back to the XSLT language reference](/reference/xslt-reference/)
