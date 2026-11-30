---
title: "Conditions and fallback"
---

<script setup>
const example = {"engine":"xpath","program":"if (every $n in (1, 2, 3) satisfies $n gt 0) then (() otherwise \"missing\") else \"negative\"","method":"text"}
</script>

# Conditions and fallback

Branch on effective boolean value or supply a default for an empty sequence.

## Syntax

| Syntax | Behavior |
| --- | --- |
| `and, or` | Combine the effective boolean values of two operands. Use an explicit conditional when error-sensitive evaluation needs a guarded branch. |
| `if (test) then yes else no` | Evaluate the branch selected by the test. The braced form if (test) { yes } returns the empty sequence when the test fails. |
| `a otherwise b` | Return the left result when it contains items. Evaluate the fallback when the left is empty. False, zero and an empty string count as items. |
| `some $x in items satisfies test` | Return true when at least one binding satisfies the test. |
| `every $x in items satisfies test` | Return true when all bindings satisfy the test, including when there are no bindings. |

## Try it

<BookExercise :config="example" expanded />

::: details Expected result

```text
missing
```

:::

[Section in the XPath 4.0 draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html#id-conditionals)

[Back to the XPath language reference](/reference/xpath-reference/)
