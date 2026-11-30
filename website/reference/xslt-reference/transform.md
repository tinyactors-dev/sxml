---
title: "xsl:transform"
---

# xsl:transform

Use the same stylesheet module form as xsl:stylesheet. The two root names are synonyms.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `id` | `id` | — | — |
| `version` | `decimal` | Yes | — |
| `default-mode` | `eqname \| #unnamed` | — | `'#unnamed'` |
| `default-validation` | `preserve \| strip` | — | `'strip'` |
| `input-type-annotations` | `preserve \| strip \| unspecified` | — | `'unspecified'` |
| `default-collation` | `uris` | — | — |
| `extension-element-prefixes` | `prefixes` | — | — |
| `exclude-result-prefixes` | `prefixes` | — | — |
| `expand-text` | `boolean` | — | `'no'` |
| `fixed-namespaces` | `string` | — | — |
| `main-module` | `uri` | — | — |
| `schema-role` | `ncname` | — | — |
| `use-when` | `expression` | — | `true()` |
| `xpath-default-namespace` | `uri` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Child content

```text
(declarations)
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-transform)

[Back to the XSLT language reference](/reference/xslt-reference/)
