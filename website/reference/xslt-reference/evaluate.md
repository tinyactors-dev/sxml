---
title: "xsl:evaluate"
---

# xsl:evaluate

Evaluate a dynamically supplied XPath expression in a specified context. Use a regular select expression when the expression is known in the stylesheet.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `xpath` | `expression` | Yes | — |
| `as` | `sequence-type` | — | `'item()*'` |
| `base-uri` | `AVT of uri` | — | — |
| `with-params` | `expression` | — | — |
| `context-item` | `expression` | — | — |
| `namespace-context` | `expression` | — | — |
| `schema-aware` | `AVT of boolean` | — | `'no'` |
| `trusted` | `AVT of boolean` | — | `'no'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

sequence constructor

## Child content

```text
(xsl:with-param | xsl:fallback)*
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-evaluate)

[Back to the XSLT language reference](/reference/xslt-reference/)
