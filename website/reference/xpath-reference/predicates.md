---
title: "Predicates and positions"
---

<script setup>
import IconExercisePreview from '../../.vitepress/theme/IconExercisePreview.vue'
const example = {"engine":"xpath","program":"declare namespace svg = \"http:\/\/www.w3.org\/2000\/svg\";\n\narray {\n  \/svg:svg\/svg:symbol[.\/\/svg:path[starts-with(@fill, '#')]]\n    \/@id ! string(.)\n}","inputXml":"<svg xmlns=\"http:\/\/www.w3.org\/2000\/svg\">\n  <symbol id=\"search\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\"\n      d=\"M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z\"\/>\n  <\/symbol>\n  <symbol id=\"check\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\" d=\"m3 12 2-2 5 5L19 6l2 2-11 11z\"\/>\n  <\/symbol>\n  <symbol id=\"warning\" viewBox=\"0 0 24 24\">\n    <path fill=\"#f97316\" fill-rule=\"evenodd\"\n      d=\"M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z\"\/>\n  <\/symbol>\n<\/svg>\n","method":"json"}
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

<BookExercise :config="example" expanded>
  <template #preview="{ source, output }">
    <IconExercisePreview :source="source" :output="output" />
  </template>
</BookExercise>

::: details Expected result

```text
["warning"]
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-filter-expression)

[Back to the XPath language reference](/reference/xpath-reference/)
