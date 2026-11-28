---
title: fn:ends-with-subsequence
outline: [2, 3]
---

# fn:ends-with-subsequence

<span class="ref-badge ref-complete">Complete</span>

Tells whether a sequence ends with the items of another sequence, compared with `deep-equal` or with a function you give.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-ends-with-subsequence)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:ends-with-subsequence(
  $input as item()*,
  $subsequence as item()*,
  $compare as (fn($item1 as item(), $item2 as item()) as xs:boolean?)? := fn:deep-equal#2
) as xs:boolean
```

## When to use it

Use it to test a suffix of tokens or path steps, as `ends-with` tests a suffix of characters. The empty sequence is a suffix of every sequence.

## Examples

```xquery
ends-with-subsequence((1, 2, 3), (2, 3))
```

sxml prints:

```text
true()
```

### The last steps of a path

```xquery
ends-with-subsequence(tokenize("shop/orders/17/invoice", "/"), ("17", "invoice"))
```

sxml prints:

```text
true()
```

### Your own comparison

```xquery
ends-with-subsequence(("a.XML", "b.Xml"), (".xml", ".xml"), fn($item, $suffix) { ends-with(lower-case($item), $suffix) })
```

sxml prints:

```text
true()
```

## Conformance

- **W3C QT4 test suite** (`fn-ends-with-subsequence`): 33 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 11 passed, 0 failed, 0 not run here

## See also

[fn:starts-with-subsequence](/reference/fn/starts-with-subsequence), [fn:contains-subsequence](/reference/fn/contains-subsequence), [fn:ends-with](/reference/fn/ends-with), [fn:foot](/reference/fn/foot)
