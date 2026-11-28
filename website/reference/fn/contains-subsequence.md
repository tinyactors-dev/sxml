---
title: fn:contains-subsequence
outline: [2, 3]
---

# fn:contains-subsequence

<span class="ref-badge ref-complete">Complete</span>

Tells whether a sequence contains another sequence as an unbroken run of adjacent items, compared with `deep-equal` or with a function you give.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-contains-subsequence)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:contains-subsequence(
  $input as item()*,
  $subsequence as item()*,
  $compare as (fn($item1 as item(), $item2 as item()) as xs:boolean?)? := fn:deep-equal#2
) as xs:boolean
```

## When to use it

It does for sequences what `contains` does for strings: finding a run of tokens, path steps or values in order. The empty sequence is contained in every sequence. For the two ends only, use `starts-with-subsequence` or `ends-with-subsequence`.

## Examples

### The items must be adjacent

```xquery
contains-subsequence(1 to 10, (4, 5, 6)), contains-subsequence(1 to 10, (4, 6))
```

sxml prints:

```text
true()
false()
```

### A run of words

```xquery
contains-subsequence(tokenize("please ship it today"), ("ship", "it"))
```

sxml prints:

```text
true()
```

### Your own comparison

```xquery
contains-subsequence(("Paid", "Shipped"), ("PAID", "SHIPPED"), fn($a, $b) { upper-case($a) eq $b })
```

sxml prints:

```text
true()
```

## Notes

- The comparison function gets an item of `$input` first and an item of `$subsequence` second.

## Conformance

- **W3C QT4 test suite** (`fn-contains-subsequence`): 32 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 12 passed, 0 failed, 0 not run here

## See also

[fn:starts-with-subsequence](/reference/fn/starts-with-subsequence), [fn:ends-with-subsequence](/reference/fn/ends-with-subsequence), [fn:index-of](/reference/fn/index-of), [fn:deep-equal](/reference/fn/deep-equal), [fn:contains](/reference/fn/contains)
