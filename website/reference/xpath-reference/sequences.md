---
title: "Sequences and ranges"
---

<script setup>
const example = {"engine":"xpath","program":"count((10, 10, 2 to 4, ()))","method":"text"}
</script>

# Sequences and ranges

Build ordered results from zero or more items.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `()` | Create the empty sequence. |
| `(expression), a, b` | Parentheses group an expression. Commas concatenate sequences in order, preserving duplicates. A sequence does not nest inside another sequence. |
| `start to end` | Generate a sequence of consecutive integers, including both endpoints. A descending range is empty. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
5
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-sequence-expressions)

[Back to the XPath language reference](/reference/xpath-reference/)
