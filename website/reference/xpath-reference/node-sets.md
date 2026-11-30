---
title: "Node set operators"
---

<script setup>
const example = {"engine":"xpath","program":"string(((\/orders\/order[@id=\"B2\"] | \/orders\/order[@id=\"C3\"]) except \/orders\/order[last()])\/@id)","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n","method":"text"}
</script>

# Node set operators

Combine nodes by identity and return them in document order.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `union, \|` | Return every node from either operand, once. |
| `intersect` | Return nodes in both operands. |
| `except` | Return nodes in the left operand that are absent from the right. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
B2
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-sequence-expressions)

[Back to the XPath language reference](/reference/xpath-reference/)
