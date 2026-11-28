---
title: fn:default-collation
outline: [2, 3]
---

# fn:default-collation

<span class="ref-badge ref-complete">Complete</span>

Returns the URI of the collation that string comparisons, sorting and functions such as `compare` and `distinct-values` use when no collation is passed.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing the context](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-default-collation)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:default-collation() as xs:string
```

## When to use it

sxml's default is the Unicode codepoint collation, which compares characters by number: case-sensitive, with `"B"` before `"a"`. An XQuery prolog can change it with `declare default collation`.

## Examples

### The codepoint collation by default

```xquery
default-collation()
```

sxml prints:

```text
"http://www.w3.org/2005/xpath-functions/collation/codepoint"
```

### Changing it in an XQuery prolog

```xquery
declare default collation "http://www.w3.org/2013/collation/UCA?strength=primary";
default-collation(), "a" = "A"
```

sxml prints:

```text
"http://www.w3.org/2013/collation/UCA?strength=primary"
true()
```

## Notes

- A collation URI sxml does not support in `declare default collation` is a static error, `XQST0038`.

## Conformance

- **W3C QT4 test suite** (`fn-default-collation`): 7 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:compare](/reference/fn/compare), [fn:collation](/reference/fn/collation), [fn:default-language](/reference/fn/default-language)
