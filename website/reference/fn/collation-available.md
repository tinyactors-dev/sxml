---
title: fn:collation-available
outline: [2, 3]
---

# fn:collation-available

<span class="ref-badge ref-complete">Complete</span>

Tells whether sxml recognizes a collation URI, so that a query can choose a fallback before a call that would fail with `FOCH0002`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison of strings](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-collation-available)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:collation-available($collation as xs:string) as xs:boolean
```

## When to use it

Use it to guard code that takes its collation from outside, such as a user's language setting: test the URI first and fall back to the default collation when it is not available.

## Examples

### Built-in collations

```xquery
collation-available("http://www.w3.org/2005/xpath-functions/collation/codepoint"),
collation-available(collation({ "lang": "de" }))
```

sxml prints:

```text
true()
true()
```

### An unknown URI

```xquery
collation-available("http://example.com/my-collation")
```

sxml prints:

```text
false()
```

### Choosing a fallback

With `$wanted` bound to:

```xquery
"http://example.com/my-collation"
```

```xquery
let $c := if (collation-available($wanted)) then $wanted else default-collation()
return compare("a", "b", $c)
```

sxml prints:

```text
-1
```

## Notes

- A UCA collation for a language sxml does not know is still available unless it says `fallback=no`: sxml then falls back to the root collation.

## Conformance

- **W3C QT4 test suite** (`fn-collation-available`): 8 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:collation](/reference/fn/collation), [fn:default-collation](/reference/fn/default-collation), [fn:compare](/reference/fn/compare)
