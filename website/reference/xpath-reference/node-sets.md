---
title: "Node set operators"
---

<script setup>
const example = {"engine":"xpath","program":"declare namespace svg = \"http:\/\/www.w3.org\/2000\/svg\";\nstring(((\/svg:svg\/svg:symbol[@id=\"check\"] | \/svg:svg\/svg:symbol[@id=\"warning\"]) except \/svg:svg\/svg:symbol[last()])\/@id)","inputXml":"<svg xmlns=\"http:\/\/www.w3.org\/2000\/svg\">\n  <symbol id=\"search\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\"\n      d=\"M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z\"\/>\n  <\/symbol>\n  <symbol id=\"check\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\" d=\"m3 12 2-2 5 5L19 6l2 2-11 11z\"\/>\n  <\/symbol>\n  <symbol id=\"warning\" viewBox=\"0 0 24 24\">\n    <path fill=\"#f97316\" fill-rule=\"evenodd\"\n      d=\"M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z\"\/>\n  <\/symbol>\n<\/svg>\n","method":"text"}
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
check
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-sequence-expressions)

[Back to the XPath language reference](/reference/xpath-reference/)
