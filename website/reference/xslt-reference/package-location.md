---
title: "xsl:package-location"
---

# xsl:package-location

Provide a location hint for a package named by xsl:use-package. Package resolution is handled by the host.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `href` | `uri` | Yes | — |
| `path-in-archive` | `string` | — | — |
| `archive-type` | `string` | — | — |
| `is-priority` | `boolean` | — | `true()` |
| `format` | `string` | — | — |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:use-package`](/reference/xslt-reference/use-package)

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-package-location)

[Back to the XSLT language reference](/reference/xslt-reference/)
