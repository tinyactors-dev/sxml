---
title: "Arithmetic"
---

<script setup>
const example = {"engine":"xpath","program":"2 * (3 + 4) + (13 idiv 3) + (14 mod 3)","method":"text"}
</script>

# Arithmetic

Calculate with numbers and supported date or duration operands.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `+a, -a` | Apply a unary sign. |
| `a + b, a - b` | Add and subtract. The operand types determine whether arithmetic is numeric, temporal, or duration-based. |
| `*, ×` | Multiply. The sxml grammar also accepts the multiplication sign. |
| `div, ÷` | Divide. The sxml grammar also accepts the division sign. |
| `idiv, mod` | Compute a truncated integer quotient or the remainder. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
20
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-arithmetic)

[Back to the XPath language reference](/reference/xpath-reference/)
