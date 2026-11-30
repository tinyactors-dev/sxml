---
title: "xsl:assert"
---

# xsl:assert

Check a stylesheet invariant when assertions are enabled. Add a description to help diagnose the failed condition.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `test` | `expression` | Yes | — |
| `select` | `expression` | — | — |
| `error-code` | `AVT of eqname` | — | `'Q{http://www.w3.org/2005/xqt-errors}XTMM9001'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-assert)

[Back to the XSLT language reference](/reference/xslt-reference/)
