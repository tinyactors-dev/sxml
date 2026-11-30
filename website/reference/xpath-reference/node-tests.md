---
title: "Names and node tests"
---

<script setup>
const example = {"engine":"xpath","program":"declare namespace svg = \"http:\/\/www.w3.org\/2000\/svg\";\ncount(\/svg:svg\/*:symbol\/attribute::id)","inputXml":"<svg xmlns=\"http:\/\/www.w3.org\/2000\/svg\">\n  <symbol id=\"search\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\"\n      d=\"M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z\"\/>\n  <\/symbol>\n  <symbol id=\"check\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\" d=\"m3 12 2-2 5 5L19 6l2 2-11 11z\"\/>\n  <\/symbol>\n  <symbol id=\"warning\" viewBox=\"0 0 24 24\">\n    <path fill=\"#f97316\" fill-rule=\"evenodd\"\n      d=\"M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z\"\/>\n  <\/symbol>\n<\/svg>\n","method":"text"}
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
