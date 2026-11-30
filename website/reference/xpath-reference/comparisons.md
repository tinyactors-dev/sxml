---
title: "Value, general and node comparisons"
---

<script setup>
const example = {"engine":"xpath","program":"(1, 2) = 2 and (1, 2) != 2","method":"text"}
</script>

# Value, general and node comparisons

Choose between comparing single values, searching for a matching pair, and comparing nodes.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `eq ne lt le gt ge` | Compare single atomic values after atomization. An empty operand yields the empty sequence. |
| `= != < <= > >=` | Compare atomized sequences. A comparison succeeds if any pair satisfies it, so = and != can both be true for the same two sequences. |
| `is, is-not` | Test whether two single node operands are the same node or distinct nodes. |
| `<<, precedes, >>, follows` | Compare nodes by strict document order. |
| `precedes-or-is, follows-or-is` | Compare nodes by document order with identity included. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
true
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-comparisons)

[Back to the XPath language reference](/reference/xpath-reference/)
