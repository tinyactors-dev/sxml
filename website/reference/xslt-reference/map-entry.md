---
title: "xsl:map-entry"
---

[See it in the `xsl:map` example](/reference/xslt-reference/map#try-it).

# xsl:map-entry

Supply a key and value as an entry for map construction. Use select or the body to compute the value.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `key` | `expression` | Yes | — |
| `select` | `expression` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-map-entry)

[Back to the XSLT language reference](/reference/xslt-reference/)
