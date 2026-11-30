---
title: "Literals and string expressions"
---

<script setup>
const example = {"engine":"xpath","program":"\"Icon \" || \"check\"","method":"text"}
</script>

# Literals and string expressions

Write numbers, strings and names, or interpolate a computed string.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `42, 0x2a, 0b101010, 1_000, 1.5, 1.5e2` | Write integer, hexadecimal, binary, grouped-digit, decimal, and double literals. |
| `'it''s', "a""b"` | Use either quote as a delimiter. Double the same quote to put it in the value. |
| `#Q{urn:example}id` | Create a QName value. Use # with a lexical name in the static namespace context or with a URI-qualified name. |
| `a \|\| b` | Concatenate two strings after the operator’s conversions. |
| `` `Total {expression}` `` | A string template inserts expression results between fixed text parts. |
| `(: comment :)` | Add a comment between tokens. Comments can nest. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
Icon check
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-primary-expressions)

[Back to the XPath language reference](/reference/xpath-reference/)
