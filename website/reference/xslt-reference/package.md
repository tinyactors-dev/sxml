---
title: "xsl:package"
---

# xsl:package

Define a separately compiled package with named components and a visibility boundary. Use explicit visibility when other packages need a stable API.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `id` | `id` | — | — |
| `name` | `uri` | — | — |
| `package-version` | `string` | — | `'1'` |
| `version` | `decimal` | Yes | — |
| `input-type-annotations` | `preserve \| strip \| unspecified` | — | `'unspecified'` |
| `declared-modes` | `boolean` | — | `'yes'` |
| `default-mode` | `eqname \| #unnamed` | — | `'#unnamed'` |
| `default-validation` | `preserve \| strip` | — | `'strip'` |
| `default-collation` | `uris` | — | — |
| `extension-element-prefixes` | `prefixes` | — | — |
| `exclude-result-prefixes` | `prefixes` | — | — |
| `expand-text` | `boolean` | — | `'no'` |
| `fixed-namespaces` | `string` | — | — |
| `schema-role` | `ncname` | — | — |
| `use-when` | `expression` | — | `true()` |
| `xpath-default-namespace` | `uri` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Child content

```text
((xsl:expose | declarations)*)
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-package)

[Back to the XSLT language reference](/reference/xslt-reference/)
