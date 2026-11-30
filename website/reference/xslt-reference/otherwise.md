---
title: "xsl:otherwise"
---

[See it in the `xsl:choose` example](/reference/xslt-reference/choose#try-it).

# xsl:otherwise

Define the fallback branch for a choose or switch. Put it after the other branches.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:choose`](/reference/xslt-reference/choose)

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-otherwise)

[Back to the XSLT language reference](/reference/xslt-reference/)
