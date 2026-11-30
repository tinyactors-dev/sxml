---
title: "xsl:text"
---

[See it in the `Text value templates` example](/reference/xslt-reference/text-value-templates#try-it).

# xsl:text

Add literal text to the result. Use it to make intended whitespace explicit, including a single space.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `select` | `expression` | — | — |
| `separator` | `AVT of string` | — | — |
| `cdata` | `AVT of boolean` | — | `'no'` |
| `disable-output-escaping` | `boolean` | — | `'no'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-text)

[Back to the XSLT language reference](/reference/xslt-reference/)
