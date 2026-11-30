---
title: "Maps, arrays and lookup"
---

<script setup>
const example = {"engine":"xpath","program":"map { \"prices\": [5, 7] }?prices?2","method":"text"}
</script>

# Maps, arrays and lookup

Build structured values and read their contents.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `map { key: value }, { key: value }` | Construct a map. Map keys are atomic values, and values are sequences. |
| `[a,b], array { items }` | Square brackets make one member per written expression. The curly constructor makes one member per item in its result. |
| `object?key, object?(expression), object?*` | Look up a map key or an array’s one-based index. Use a computed key or return every value with *. |
| `?key, ?*, ?(expression)` | Look up a key on the current context item. This is unary lookup. |
| `left but with right` | Copy a record with field overrides supplied by the map on the right. The result retains the record type and must satisfy its field constraints. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
7
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-maps-and-arrays)

[Back to the XPath language reference](/reference/xpath-reference/)
