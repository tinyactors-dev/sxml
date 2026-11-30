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
| `1 · ,` | Comma joins sequences. Associative. |
| `2 · for, let, some, every, if` | Binding or control forms with their own delimited parts. |
| `3 · or` | Boolean disjunction. Associative. |
| `4 · and` | Boolean conjunction. Associative. |
| `5 · eq ne lt le gt ge, = != < <= > >=, is is-not << >> precedes follows precedes-or-is follows-or-is` | Value, general and node comparisons. Use parentheses to compare the result of a comparison. |
| `6 · otherwise` | Fallback when the left operand is empty. Associative. |
| `7 · \|\|` | String concatenation. Associative. |
| `8 · to` | Integer range. Use parentheses to delimit range bounds that are themselves range expressions. |
| `9 · + -` | Binary addition and subtraction. Left to right. |
| `10 · * × div ÷ idiv mod` | Multiplication, division and remainder. Left to right. |
| `11 · union \|` | Node union. Associative. |
| `12 · intersect except` | Node intersection and difference. Left to right. |
| `13 · but with` | Record update. Left to right. |
| `14 · instance of` | Test a sequence type. |
| `15 · treat as` | Assert a sequence type. |
| `16 · coerce as` | Request function conversion rules. This draft operator postdates the sxml grammar used for these exercises. |
| `17 · castable as` | Test a cast. |
| `18 · cast as` | Convert a value. |
| `19 · ->` | Sequence pipeline. Parentheses make grouping explicit when composing pipelines. |
| `20 · => =!>` | Whole-sequence and mapping arrows. Left to right. |
| `21 · - +` | Unary signs. Right to left. |
| `22 · !` | Simple map. Left to right. |
| `23 · / //` | Paths. Left to right. |
| `24 · a[b], a?b, a(b), =?>` | Postfix filter, lookup, dynamic call, and method call. Left to right. |
| `25 · ?key` | Unary lookup. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
14
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-precedence-order)

[Back to the XPath language reference](/reference/xpath-reference/)
