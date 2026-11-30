---
title: "Names and node tests"
---

<script setup>
const example = {"engine":"xpath","program":"count(\/orders\/*:order\/attribute::id)","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n","method":"text"}
</script>

# Names and node tests

Filter an axis by name, namespace, node kind, or type.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `prefix:name, Q{uri}name` | Test the expanded name. A URI-qualified name can name the namespace directly. |
| `*, prefix:*, *:name, Q{uri}*` | Match any name, all names in the specified namespace, or a local name in any namespace. |
| `node(), xnode(), jnode()` | Select nodes by the generalized, XML, or structured node tests. Structured-node selection depends on the processor’s supported data model. |
| `element(), attribute(), document-node()` | Test the corresponding node kind. Supply a name and optional type where permitted. |
| `text(), comment(), processing-instruction(), namespace-node()` | Select another XML node kind. processing-instruction also accepts a target. |
| `schema-element(), schema-attribute()` | Test against a declaration in the static schema context. |
| `axis::(one \| two), axis::{expression}` | Use a union of tests or compute the selector in an explicit axis step. |
| `declare namespace p = 'uri';` | Bind a prefix in the standalone expression. declare default element namespace sets the namespace for unprefixed element names. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
3
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-selectors-for-xnodes)

[Back to the XPath language reference](/reference/xpath-reference/)
