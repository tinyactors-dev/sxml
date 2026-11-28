---
title: fn:contains-token
outline: [2, 3]
---

# fn:contains-token

<span class="ref-badge ref-complete">Complete</span>

Tests whether a whitespace-separated list of tokens, such as an HTML `class` attribute, contains a given token as a whole word.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison of strings](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-contains-token)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:contains-token(
  $value as xs:string*,
  $token as xs:string,
  $collation as xs:string? := fn:default-collation()
) as xs:boolean
```

## When to use it

Use it instead of `contains` for lists of names: `contains(@class, "nav")` also matches `navbar`, while `contains-token(@class, "nav")` matches only the token `nav`. It replaces the XPath 1.0 idiom `contains(concat(" ", normalize-space(@class), " "), " nav ")`.

## Examples

### Whole tokens only

```xquery
contains-token("btn btn-primary", "btn"), contains-token("btn-primary", "btn")
```

sxml prints:

```text
true()
false()
```

### Selecting by class

With this document as the context item:

```xml
<ul><li class="item active">a</li><li class="item">b</li><li class="inactive">c</li></ul>
```

```xquery
//li[contains-token(@class, "active")] ! string()
```

sxml prints:

```text
"a"
```

### The token is trimmed, a sequence is searched whole

```xquery
contains-token(("red green", "blue"), " blue ")
```

sxml prints:

```text
true()
```

### Case-insensitive with a collation

```xquery
contains-token("Draft Final", "final",
  "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive")
```

sxml prints:

```text
true()
```

## Notes

- A token that is empty or only whitespace never matches, so `contains-token("a", "")` is `false()`. A token with inner whitespace, such as `"a b"`, cannot match either.

## Conformance

- **W3C QT4 test suite** (`fn-contains-token`): 48 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:contains](/reference/fn/contains), [fn:tokenize](/reference/fn/tokenize), [fn:index-of](/reference/fn/index-of)
