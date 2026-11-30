---
title: "xsl:stylesheet"
---

# xsl:stylesheet

Declare the root of a stylesheet module. Put declarations and template rules inside it. Set version to the XSLT version you are targeting.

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
| `expand-text` | `boolean` | — | — |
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

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-stylesheet)

[Back to the XSLT language reference](/reference/xslt-reference/)
