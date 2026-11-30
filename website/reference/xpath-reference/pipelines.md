---
title: "Simple map, pipeline and arrows"
---

<script setup>
const example = {"engine":"xpath","program":"(1 to 3) ! (. * 2) => sum()","method":"text"}
</script>

# Simple map, pipeline and arrows

Pass results into a second expression or the first argument of a function.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `items ! expression` | Evaluate the right expression for each item with the item as context. Results retain iteration order and can be any items. |
| `value -> expression` | Evaluate the right expression with the entire left value as context. This is a sequence pipeline. |
| `value => f(args)` | Call f with the entire left value as the first argument. |
| `items =!> f(args)` | Call f once per item on the left, passing that item as the first argument. |
| `object =?> method(args)` | Invoke a method looked up on the object, passing the object as the receiver. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
12
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-pipeline-operator)

[Back to the XPath language reference](/reference/xpath-reference/)
