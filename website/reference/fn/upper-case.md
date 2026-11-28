---
title: fn:upper-case
outline: [2, 3]
---

# fn:upper-case

<span class="ref-badge ref-complete">Complete</span>

Converts every letter of a string to upper case with Unicode's full case mappings, which may change its length: "ß" becomes "SS".

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-upper-case)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:upper-case($value as xs:string?) as xs:string
```

## When to use it

Use it to display text in capitals or to normalize codes that are case-insensitive by convention, such as currency or country codes. For case-insensitive comparison, a collation (`compare`, `contains` with the html-ascii-case-insensitive or a UCA collation) is more correct than converting both sides.

## Examples

### Letters change, others stay

```xquery
upper-case("order #42, eur")
```

sxml prints:

```text
"ORDER #42, EUR"
```

### A mapping may lengthen the string

```xquery
upper-case("straße"), string-length(upper-case("straße"))
```

sxml prints:

```text
"STRASSE"
7
```

### A number is not a string

```xquery
upper-case(123)
```

raises `err:XPTY0004`.

## Notes

- The mapping ignores the language: Turkish dotless and dotted i are not treated specially. The empty sequence gives `""`.

## Conformance

- **W3C QT4 test suite** (`fn-upper-case`): 28 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:lower-case](/reference/fn/lower-case), [fn:translate](/reference/fn/translate), [fn:compare](/reference/fn/compare), [fn:collation](/reference/fn/collation)
