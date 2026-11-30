---
title: "xsl:decimal-format"
---

# xsl:decimal-format

Set the symbols used by format-number, for example decimal and grouping separators. A named declaration lets one stylesheet use several conventions.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `name` | `eqname` | — | — |
| `decimal-separator` | `string` | — | `'.'` |
| `grouping-separator` | `string` | — | `','` |
| `infinity` | `string` | — | `'Infinity'` |
| `minus-sign` | `string` | — | `'-'` |
| `exponent-separator` | `string` | — | `'e'` |
| `NaN` | `string` | — | `'NaN'` |
| `percent` | `string` | — | `'%'` |
| `per-mille` | `string` | — | `'‰'` |
| `zero-digit` | `char` | — | `'0'` |
| `digit` | `char` | — | `'#'` |
| `pattern-separator` | `char` | — | `';'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:package`](/reference/xslt-reference/package), [`xsl:stylesheet`](/reference/xslt-reference/stylesheet), [`xsl:transform`](/reference/xslt-reference/transform)

## Child content

```text
empty
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-decimal-format)

[Back to the XSLT language reference](/reference/xslt-reference/)
