---
title: "Axes"
---

<script setup>
const example = {"engine":"xpath","program":"declare namespace svg = \"http:\/\/www.w3.org\/2000\/svg\";\nstring(\/svg:svg\/svg:symbol[@id=\"warning\"]\/preceding-sibling::svg:symbol[1]\/@id)","inputXml":"<svg xmlns=\"http:\/\/www.w3.org\/2000\/svg\">\n  <symbol id=\"search\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\"\n      d=\"M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z\"\/>\n  <\/symbol>\n  <symbol id=\"check\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\" d=\"m3 12 2-2 5 5L19 6l2 2-11 11z\"\/>\n  <\/symbol>\n  <symbol id=\"warning\" viewBox=\"0 0 24 24\">\n    <path fill=\"#f97316\" fill-rule=\"evenodd\"\n      d=\"M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z\"\/>\n  <\/symbol>\n<\/svg>\n","method":"text"}
</script>

# Axes

Choose where a step looks from the context node.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `child::` | Immediate children. |
| `descendant::` | Children at every depth. |
| `descendant-or-self::` | The context node and its descendants. |
| `parent::` | The immediate parent. |
| `ancestor::` | Parents at every depth, nearest first for predicate positions. |
| `ancestor-or-self::` | The node followed by its ancestors for predicate positions. |
| `following-sibling::` | Siblings after the node. |
| `preceding-sibling::` | Siblings before the node, nearest first for predicate positions. |
| `following::` | Later nodes in document order, excluding descendants and attribute and namespace nodes. |
| `preceding::` | Earlier nodes in document order, excluding ancestors and attribute and namespace nodes. |
| `self::` | The context node if it passes the test. |
| `attribute::` | Attributes of the context element. |
| `namespace::` | The namespace nodes in scope on the context element. |
| `following-or-self::` | The context node and the following axis. |
| `preceding-or-self::` | The context node and the preceding axis. |
| `following-sibling-or-self::` | The context node and the following sibling axis. |
| `preceding-sibling-or-self::` | The context node and the preceding sibling axis. |
| `item::` | Select JNodes corresponding to the items of the wrapped sequence, including the singleton case. This axis applies to JNodes. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
check
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-axis-steps)

[Back to the XPath language reference](/reference/xpath-reference/)
