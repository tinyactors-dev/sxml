---
title: "Paths and focus"
---

<script setup>
const example = {"engine":"xpath","program":"declare namespace svg = \"http:\/\/www.w3.org\/2000\/svg\";\nlocal-name(\/svg:svg\/svg:symbol[@id = \"check\"]\/..)","inputXml":"<svg xmlns=\"http:\/\/www.w3.org\/2000\/svg\">\n  <symbol id=\"search\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\"\n      d=\"M10 3a7 7 0 1 0 4.9 12l5.1 5 1.4-1.4-5.1-5A7 7 0 0 0 10 3zm0 2a5 5 0 1 1 0 10 5 5 0 0 1 0-10z\"\/>\n  <\/symbol>\n  <symbol id=\"check\" viewBox=\"0 0 24 24\">\n    <path fill=\"currentColor\" d=\"m3 12 2-2 5 5L19 6l2 2-11 11z\"\/>\n  <\/symbol>\n  <symbol id=\"warning\" viewBox=\"0 0 24 24\">\n    <path fill=\"#f97316\" fill-rule=\"evenodd\"\n      d=\"M12 2 1 21h22L12 2zm-1 6h2v6h-2zm1 8a1 1 0 1 0 0 2 1 1 0 0 0 0-2z\"\/>\n  <\/symbol>\n<\/svg>\n","method":"text"}
</script>

# Paths and focus

Walk a tree and address the item at the current step.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `/` | At the start, select the root of the tree. Between steps, evaluate the right step against each node on the left. Node results are put in document order with duplicates removed. |
| `//` | Insert a descendant-or-self step before the next step. //svg:symbol[1] can select the first symbol under each parent. (//svg:symbol)[1] selects the first symbol across the result. |
| `.` | Return the context item. In a predicate it is the candidate item, and in the right operand of ! or -> it is the current item or value. |
| `..` | Abbreviate parent::node(). A root node has no parent. |
| `@name` | Abbreviate attribute::name. Use @* for every attribute on an element. |
| `name` | Abbreviate child::name in an ordinary step. A bare name tests a QName using the static namespace context. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
svg
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-path-expressions)

[Back to the XPath language reference](/reference/xpath-reference/)
