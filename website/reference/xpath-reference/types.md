---
title: "Type tests and conversions"
---

<script setup>
const example = {"engine":"xpath","program":"\"42\" castable as xs:integer and (\"42\" cast as xs:integer) instance of xs:integer","method":"text"}
</script>

# Type tests and conversions

Test a value’s type or request a conversion.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `value instance of Type` | Return whether the value matches the sequence type. |
| `value treat as Type` | Assert that a value already matches the type. This leaves the value unchanged on success. |
| `value cast as Type, value castable as Type` | Convert a value to the specified target, or ask whether the cast would succeed. |
| `value coerce as Type` | Apply function conversion rules to a sequence type. This operator is in the current draft. The sxml grammar used for these exercises predates it. |
| `Type?, Type*, Type+, empty-sequence()` | Allow zero or one, zero or more, one or more, or exactly zero items. A type with no indicator requires exactly one. |
| `item(), map(K,V), array(T), record(...), fn(...) as T` | Describe general items and structured or callable values. Wildcard forms such as map(*) accept any map. |
| `enum(...), (TypeA \| TypeB)` | Specify allowed values or alternative item types. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
true
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-expressions-on-datatypes)

[Back to the XPath language reference](/reference/xpath-reference/)
