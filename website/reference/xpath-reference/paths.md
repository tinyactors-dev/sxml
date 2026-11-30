---
title: "Paths and focus"
---

<script setup>
const example = {"engine":"xpath","program":"name(\/orders\/order[@id = \"B2\"]\/..)","inputXml":"<orders>\n  <order id=\"A1\" quantity=\"2\" unit-price=\"12.50\"\/>\n  <order id=\"B2\" quantity=\"4\" unit-price=\"7.00\"\/>\n  <order id=\"C3\" quantity=\"3\" unit-price=\"5.00\"\/>\n<\/orders>\n","method":"text"}
</script>

# Paths and focus

Walk a tree and address the item at the current step.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `/` | At the start, select the root of the tree. Between steps, evaluate the right step against each node on the left. Node results are put in document order with duplicates removed. |
| `//` | Insert a descendant-or-self step before the next step. //order[1] can select the first order under each parent. (//order)[1] selects the first order across the result. |
| `.` | Return the context item. In a predicate it is the candidate item, and in the right operand of ! or -> it is the current item or value. |
| `..` | Abbreviate parent::node(). A root node has no parent. |
| `@name` | Abbreviate attribute::name. Use @* for every attribute on an element. |
| `name` | Abbreviate child::name in an ordinary step. A bare name tests a QName using the static namespace context. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
orders
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-path-expressions)

[Back to the XPath language reference](/reference/xpath-reference/)
