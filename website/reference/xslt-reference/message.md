---
title: "xsl:message"
---

# xsl:message

Send a diagnostic to the host. A terminating message can abort the transformation. Messages are separate from the primary result.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | — | — |
| `terminate` | `AVT of boolean` | — | `'no'` |
| `error-code` | `AVT of eqname` | — | `'Q{http://www.w3.org/2005/xqt-errors}XTMM9000'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-message)

[Back to the XSLT language reference](/reference/xslt-reference/)
