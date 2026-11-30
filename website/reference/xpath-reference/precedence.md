---
title: "Operator precedence"
---

<script setup>
const example = {"engine":"xpath","program":"2 + 3 * 4","method":"text"}
</script>

# Operator precedence

Read the binding order from loosest to tightest. Parentheses make grouping explicit.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `1–4` | Comma; for, let, some, every and if; or; and. |
| `5–8` | Comparisons; otherwise; string concatenation; to. |
| `9–13` | Binary addition and subtraction; multiplication and division; union; intersect and except; but with. |
| `14–18` | instance of; treat as; coerce as in the current draft; castable as; cast as. |
| `19–21` | Pipeline; both arrows; unary plus and minus. |
| `22–25` | Simple map; paths; postfix expressions; unary lookup. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
14
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-precedence-order)

[Back to the XPath language reference](/reference/xpath-reference/)
