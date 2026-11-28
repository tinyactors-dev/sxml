---
title: fn:starts-with-subsequence
outline: [2, 3]
---

# fn:starts-with-subsequence

<span class="ref-badge ref-complete">Complete</span>

Tells whether a sequence begins with the items of another sequence, compared with `deep-equal` or with a function you give.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-starts-with-subsequence)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:starts-with-subsequence(
  $input as item()*,
  $subsequence as item()*,
  $compare as (fn($item1 as item(), $item2 as item()) as xs:boolean?)? := fn:deep-equal#2
) as xs:boolean
```

## When to use it

Use it to test a prefix of tokens or path steps, as `starts-with` tests a prefix of characters. The empty sequence is a prefix of every sequence.

## Examples

```xquery
starts-with-subsequence(("GET", "/orders", "HTTP/1.1"), "GET")
```

sxml prints:

```text
true()
```

### A path prefix

```xquery
starts-with-subsequence(tokenize("api/v2/orders/17", "/"), ("api", "v2")),
starts-with-subsequence(tokenize("api/v1/orders", "/"), ("api", "v2"))
```

sxml prints:

```text
true()
false()
```

### Numbers are compared by value

```xquery
starts-with-subsequence((1, 2, 3), (1.0, 2e0))
```

sxml prints:

```text
true()
```

## Conformance

- **W3C QT4 test suite** (`fn-starts-with-subsequence`): 33 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 11 passed, 0 failed, 0 not run here

## See also

[fn:ends-with-subsequence](/reference/fn/ends-with-subsequence), [fn:contains-subsequence](/reference/fn/contains-subsequence), [fn:starts-with](/reference/fn/starts-with), [fn:head](/reference/fn/head)
