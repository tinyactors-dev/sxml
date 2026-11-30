---
title: "xsl:strip-space"
---

[See it in the `Match patterns` example](/reference/xslt-reference/patterns#try-it).

# xsl:strip-space

Discard whitespace-only text children of the named source elements, subject to whitespace preservation rules. This affects source processing, not output indentation.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `elements` | `tokens` | Yes | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-strip-space)

[Back to the XSLT language reference](/reference/xslt-reference/)
