---
title: "xsl:catch"
---

[See it in the `xsl:try` example](/reference/xslt-reference/try#try-it).

# xsl:catch

Handle errors selected by an error-name test in xsl:try. Error variables let the handler inspect details.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `errors` | `tokens` | — | `'*'` |
| `select` | `expression` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:try`](/reference/xslt-reference/try)

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-catch)

[Back to the XSLT language reference](/reference/xslt-reference/)
