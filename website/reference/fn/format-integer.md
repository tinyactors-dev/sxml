---
title: fn:format-integer
outline: [2, 3]
---

# fn:format-integer

<span class="ref-badge ref-complete">Complete</span>

Formats an integer as text by a picture: padded digits, grouping separators, Roman numerals, letters, words, ordinals ("3rd", "Third"), or digits in another base.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Formatting integers](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-format-integer)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:format-integer(
  $value as xs:integer?,
  $picture as xs:string,
  $language as xs:string? := ()
) as xs:string
```

## When to use it

Use it for numbering in documents (section "iv", appendix "B", "Chapter Twenty-One"), invoice numbers padded to a width (`"000001"`), and hexadecimal output (`"16^xx"`). For numbers with fractions, percentages or a decimal separator, use `format-number`.

## Examples

### Padding and grouping

```xquery
format-integer(7, "001"), format-integer(1234567, "#,##0")
```

sxml prints:

```text
"007"
"1,234,567"
```

### Roman numerals, letters and words

```xquery
format-integer(14, "I"), format-integer(28, "A"), format-integer(21, "Ww")
```

sxml prints:

```text
"XIV"
"AB"
"Twenty-one"
```

### Ordinals, with the ;o modifier

```xquery
format-integer(22, "1;o"), format-integer(3, "Ww;o")
```

sxml prints:

```text
"22nd"
"Third"
```

### Another base: the radix before ^, digits as x or X

```xquery
format-integer(255, "16^xx"), format-integer(48879, "16^XXXX"), format-integer(5, "2^xxxx")
```

sxml prints:

```text
"ff"
"BEEF"
"0101"
```

```xquery
format-integer(12, "")
```

raises `err:FODF1310`.

## Notes

- The third argument selects the language for words and ordinals: `format-integer(5, "w", "fr")` is `"cinq"`.
- A picture without a digit is not a digit pattern, so it falls back to plain digits: `format-integer(1500000, "#_###")` is `"1500000"`, not `"1_500_000"`. Write `"#_##0"`.
- The value must be an integer: `format-integer(1.5, "1")` raises `XPTY0004`. Round first with `round` or `floor`.

## Conformance

- **W3C QT4 test suite** (`fn-format-integer`): 102 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 20 not run here

## See also

[fn:format-number](/reference/fn/format-number), [fn:parse-integer](/reference/fn/parse-integer), [fn:string](/reference/fn/string)
