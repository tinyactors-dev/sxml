---
title: fn:collation
outline: [2, 3]
---

# fn:collation

<span class="ref-badge ref-complete">Complete</span>

Builds a Unicode Collation Algorithm collation URI from a map of properties such as `lang`, `strength` and `numeric`, so you need not write the query string by hand.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison of strings](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-collation)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:collation($options as map(*)) as xs:string
```

## When to use it

Pass the result wherever a function takes a collation: `compare`, `sort`, `distinct-values`, `contains`, `collation-key`. Building the URI with this function avoids spelling mistakes in the keywords and converts booleans to the `yes` and `no` the URI syntax expects.

## Examples

### The URI it builds

```xquery
collation({ "lang": "de", "strength": "primary" })
```

sxml prints:

```text
"http://www.w3.org/2013/collation/UCA?lang=de;strength=primary"
```

### Numbers inside strings sort by value

```xquery
sort(("item10", "item9", "item1"), collation({ "numeric": true() }))
```

sxml prints:

```text
"item1"
"item9"
"item10"
```

### Primary strength ignores case and accents

```xquery
compare("Résumé", "resume", collation({ "strength": "primary" }))
```

sxml prints:

```text
0
```

## Notes

- Recognized options must match their declared types and allowed values. An invalid strength or case order raises `XPTY0004`.
- The function only builds the string; it does not check that the collation exists. Test it with `collation-available` before relying on it.
- With no options, `collation({})` is the bare `http://www.w3.org/2013/collation/UCA`, the root collation.

## Conformance

- **W3C QT4 test suite** (`fn-collation`): 74 passed, 7 failed, 0 errors, 8 wrong error codes, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 2 not run here

::: details Test suite discrepancies

- `fn-collation/fn-collation-UCA-012` (XP40 XQ40, fail). F&O 4.0 §5.2.9 constrains collation option values to their declared types. The fixture passes an out-of-range enumeration or an invalid boolean.
- `fn-collation/fn-collation-UCA-013` (XP40 XQ40, fail). F&O 4.0 §5.2.9 constrains collation option values to their declared types. The fixture passes an out-of-range enumeration or an invalid boolean.
- `fn-collation/fn-collation-UCA-014` (XP40 XQ40, fail). F&O 4.0 §5.2.9 constrains collation option values to their declared types. The fixture passes an out-of-range enumeration or an invalid boolean.
- `fn-collation/fn-collation-UCA-015` (XP40 XQ40, fail). F&O 4.0 §5.2.9 constrains collation option values to their declared types. The fixture passes an out-of-range enumeration or an invalid boolean.
- `fn-collation/fn-collation-UCA-016` (XP40 XQ40, fail). F&O 4.0 §5.2.9 constrains collation option values to their declared types. The fixture passes an out-of-range enumeration or an invalid boolean.
- `fn-collation/fn-collation-UCA-017` (XP40 XQ40, fail). F&O 4.0 §5.2.9 constrains collation option values to their declared types. The fixture passes an out-of-range enumeration or an invalid boolean.
- `fn-collation/fn-collation-UCA-019` (XP40 XQ40, fail). F&O 4.0 §5.2.9 constrains collation option values to their declared types. The fixture passes an out-of-range enumeration or an invalid boolean.

:::

## See also

[fn:collation-available](/reference/fn/collation-available), [fn:collation-key](/reference/fn/collation-key), [fn:compare](/reference/fn/compare), [fn:sort](/reference/fn/sort), [fn:default-collation](/reference/fn/default-collation)
