---
title: "xsl:field"
---

# xsl:field

Declare a field inside an xsl:record-type. Its declaration can describe a type and other field rules.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `ncname` | Yes | — |
| `as` | `sequence-type` | — | `'item()*'` |
| `fixed` | `boolean` | — | `'no'` |
| `select` | `expression` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:record-type`](/reference/xslt-reference/record-type)

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-field)

[Back to the XSLT language reference](/reference/xslt-reference/)
