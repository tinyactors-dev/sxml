---
title: "xsl:accumulator-rule"
---

# xsl:accumulator-rule

Update an accumulator when a node matches the rule’s pattern, in the specified traversal phase.

## Attributes

| Name | Value | Required | Default |
| --- | --- | --- | --- |
| `match` | `pattern` | Yes | — |
| `phase` | `start \| end` | — | `'start'` |
| `select` | `expression` | — | — |
| `capture` | `boolean` | — | `'no'` |

See [standard attributes](/reference/xslt-reference/standard-attributes) for scoped settings and the draft for conditional requirements.

## Where it can appear

[`xsl:accumulator`](/reference/xslt-reference/accumulator)

## Child content

```text
sequence-constructor
```

In the content model, `?` marks an optional part, `*` allows zero or more, and `+` requires at least one.

[Section in the XSLT 4.0 draft](https://qt4cg.org/specifications/xslt-40/Overview.html#element-accumulator-rule)

[Back to the XSLT language reference](/reference/xslt-reference/)
