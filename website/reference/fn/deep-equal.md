---
title: fn:deep-equal
outline: [2, 3]
---

# fn:deep-equal

<span class="ref-badge ref-complete">Complete</span>

Tells whether two sequences hold the same items in the same order, comparing nodes by their names, attributes and content, maps and arrays by their entries, and atomic values by value.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-deep-equal)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:deep-equal(
  $input1 as item()*,
  $input2 as item()*,
  $options as (xs:string | map(*))? := {}
) as xs:boolean
```

## When to use it

Use it to compare documents, query results or JSON values as a whole, as a test assertion would. An options map (new in 4.0) relaxes the rules: `"whitespace": "strip"` ignores whitespace-only text, `"ordered": false()` ignores the order of the top-level items, `"comments": true()` makes comments count.

## Examples

### Values, nodes and maps

```xquery
deep-equal((1, 2), (1.0, 2e0)), deep-equal(<a x="1"/>, <a x="1"></a>), deep-equal({ "a": 1, "b": 2 }, { "b": 2, "a": 1 })
```

sxml prints:

```text
true()
true()
true()
```

### Order matters in sequences and arrays

```xquery
deep-equal([1, 2], [2, 1]), deep-equal(("a", "b"), ("b", "a"), { "ordered": false() })
```

sxml prints:

```text
false()
true()
```

### Indentation is content unless you strip it

With `$indented` bound to:

```xquery
parse-xml("<order>
  <item/>
</order>")
```

With `$compact` bound to:

```xquery
parse-xml("<order><item/></order>")
```

```xquery
deep-equal($indented, $compact), deep-equal($indented, $compact, { "whitespace": "strip" })
```

sxml prints:

```text
false()
true()
```

### A string is not a number

```xquery
deep-equal(1, "1"), deep-equal(<n>1</n>, 1)
```

sxml prints:

```text
false()
false()
```

## Notes

- Comments and processing instructions are ignored by default, and so are prefixes and namespace declarations: names compare by namespace URI and local name. Whether two nodes are the same node never counts.
- The third argument may instead be a collation URI, as in 3.1, which is then used to compare strings.

## Conformance

- **W3C QT4 test suite** (`fn-deep-equal`): 578 passed, 5 failed, 0 errors, 4 not run
- **The specification's examples:** 22 passed, 0 failed, 0 not run here

::: details Test suite discrepancies

- `fn-deep-equal/K2-SeqDeepEqualFunc-38` (XQ40, fail). F&O 4.0 defines type-variety for element comparison as simple versus complex. The compared schema types are all complex.
- `fn-deep-equal/deep-equal-40-function-items-092` (XP40 XQ40, fail). F&O 4.0 §1.9.1 permits a negative answer for different originating expressions. One function comes from function-lookup and the other from a named function reference.
- `fn-deep-equal/deep-equal-40-function-items-106` (XP40 XQ40, fail). F&O 4.0 §1.9.1 permits a negative answer for different originating expressions. One function comes from partial-apply and the other from a partial function application expression.
- `fn-deep-equal/deep-equal-40-function-items-119` (XP40 XQ40, fail). F&O 4.0 §1.9.1 requires indistinguishable call results for function equivalence. The closures return an integer and a decimal that a type test can distinguish.
- `fn-deep-equal/deep-equal-40-function-items-120` (XP40 XQ40, fail). F&O 4.0 §1.9.1 requires indistinguishable call results for function equivalence. The closures return a string and an untyped atomic value that a type test can distinguish.

:::

## See also

[fn:atomic-equal](/reference/fn/atomic-equal), [fn:compare](/reference/fn/compare), [fn:distinct-values](/reference/fn/distinct-values), [fn:contains-subsequence](/reference/fn/contains-subsequence)
