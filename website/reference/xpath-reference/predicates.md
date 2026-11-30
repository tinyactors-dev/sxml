---
title: "Predicates and positions"
---

<script setup>
const example = {"engine":"xpath","program":"string(\/orders\/order[xs:integer(@quantity) gt 3][1]\/@id)","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n","method":"text"}
</script>

# Predicates and positions

Keep matching items and distinguish positions on an axis from positions in a sequence.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `items[condition]` | Evaluate the predicate once per item. A single number matches its position. Other results use effective boolean value. |
| `position(), last()` | Read the item’s position or the focus size inside a predicate. Use the function reference for their signatures. |
| `axis::test[1], (axis::test)[1]` | The first form uses axis order. The second filters the whole result and uses its sequence order. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
B2
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-filter-expression)

[Back to the XPath language reference](/reference/xpath-reference/)
