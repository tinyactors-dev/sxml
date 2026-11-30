---
title: "Axes"
---

<script setup>
const example = {"engine":"xpath","program":"string(\/orders\/order[@id=\"C3\"]\/preceding-sibling::order[1]\/@id)","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n","method":"text"}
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
B2
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-axis-steps)

[Back to the XPath language reference](/reference/xpath-reference/)
