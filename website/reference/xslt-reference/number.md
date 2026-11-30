---
title: "xsl:number"
---

# xsl:number

Compute and format a number, including position-based numbering of nodes. Use it for labels such as section numbers and ordered lists.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `value` | `expression` | — | — |
| `select` | `expression` | — | — |
| `level` | `single \| multiple \| any` | — | `'single'` |
| `count` | `pattern` | — | — |
| `from` | `pattern` | — | — |
| `format` | `AVT of string` | — | `'1'` |
| `lang` | `AVT of language` | — | — |
| `letter-value` | `AVT of alphabetic \| traditional` | — | — |
| `ordinal` | `AVT of string` | — | `'no'` |
| `start-at` | `AVT of string` | — | — |
| `grouping-separator` | `AVT of char` | — | — |
| `grouping-size` | `AVT of integer` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-number)

[Back to the XSLT language reference](/reference/xslt-reference/)
