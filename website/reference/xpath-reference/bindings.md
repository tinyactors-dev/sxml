---
title: "Variables, for and let"
---

<script setup>
const example = {"engine":"xpath","program":"sum(for $n at $i in (2, 4) let $weighted := $n * $i return $weighted)","method":"text"}
</script>

# Variables, for and let

Name values, iterate over items, or destructure data before computing a result.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `$name, $name as Type` | Refer to a variable by name, or attach a sequence type to the binding where syntax permits. |
| `for $x at $i in items return expression` | Evaluate the return expression for each item. The optional position variable starts at one. |
| `for member $m in array return expression` | Bind an array member at a time. A member can itself be a sequence. |
| `for key $k value $v in map return expression` | Bind keys, values, or both for map entries. Use a sort when you need a predictable ordering. |
| `let $x := expression return result` | Bind the whole evaluated sequence once per enclosing binding. |
| `let $(...), let $[...], let ${...}` | Use sequence, array, or map destructuring bindings in XPath 4.0. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
10
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-flwor-expressions)

[Back to the XPath language reference](/reference/xpath-reference/)
