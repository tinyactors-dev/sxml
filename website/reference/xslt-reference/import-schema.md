---
title: "xsl:import-schema"
---

# xsl:import-schema

Import schema types and declarations for schema-aware expressions, patterns, validation, and constructed nodes. Supply the namespace and an external location or an inline schema as appropriate.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `role` | `ncname` | — | — |
| `namespace` | `uri` | — | — |
| `schema-location` | `uri` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
xsl:xs:schema?
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-import-schema)

[Back to the XSLT language reference](/reference/xslt-reference/)
