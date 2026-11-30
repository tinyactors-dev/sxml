---
title: "xsl:merge-key"
---

# xsl:merge-key

Define a key and its ordering rules for one merge source. Compatible sources use matching key counts and settings.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | — | — |
| `lang` | `AVT of language` | — | — |
| `order` | `AVT of ascending \| descending` | — | `'ascending'` |
| `collation` | `AVT of uri` | — | — |
| `case-order` | `AVT of upper-first \| lower-first` | — | — |
| `data-type` | `AVT of text \| number \| eqname` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:merge-source`](/reference/xslt-reference/merge-source)

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-merge-key)

[Back to the XSLT language reference](/reference/xslt-reference/)
