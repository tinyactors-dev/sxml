---
title: "xsl:use-package"
---

# xsl:use-package

Depend on a named package, optionally with a version constraint. The processor or host must be able to locate the selected package.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `uri` | Yes | — |
| `package-version` | `string` | — | `'*'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
(xsl:package-location | xsl:accept | xsl:override | xsl:with-param)*
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-use-package)

[Back to the XSLT language reference](/reference/xslt-reference/)
