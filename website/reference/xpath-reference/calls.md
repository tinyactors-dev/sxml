---
title: "Function calls and references"
---

<script setup>
const example = {"engine":"xpath","program":"let $add := fn($a, $b) { $a + $b } return $add(3, 4)","method":"text"}
</script>

# Function calls and references

Call a named function, store it as a value, or bind some of its arguments.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `f(a,b), f(a, option := b)` | Invoke a known function with positional arguments and any accepted keyword arguments. |
| `f#2` | Get the function item with the indicated name and arity. |
| `$f(a), f(?, b)` | Call a function item dynamically. In an argument list, ? leaves that argument open for a later call. |
| `function($x as T) as U { ... }, fn($x) { ... }` | Construct a function item with its own parameters and body. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
7
```

:::

[Browse functions by name](/reference/#all-functions).

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-functions)

[Back to the XPath language reference](/reference/xpath-reference/)
