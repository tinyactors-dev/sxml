---
title: "Computed XML constructors"
---

<script setup>
const example = {"engine":"xpath","program":"element #total { count(1 to 3) }","method":"xml"}
</script>

# Computed XML constructors

Construct XML nodes directly in an XPath 4.0 expression.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `element #name { ... }, attribute #name { ... }` | Create a named element or attribute. Braces in the name position compute the QName. |
| `document { ... }, text { ... }` | Make a document or a text node from a sequence. |
| `comment { ... }, processing-instruction #target { ... }` | Make a comment or a processing instruction with valid XML content. |
| `namespace #prefix { ... }` | Create a namespace node from a prefix and URI. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
<total>3</total>
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-computedConstructors)

[Back to the XPath language reference](/reference/xpath-reference/)
