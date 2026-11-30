---
title: fn:format-number
outline: [2, 3]
---

# fn:format-number

<span class="ref-badge ref-complete">Complete</span>

Formats a number as text by a picture such as `"#,##0.00"`: minimum digits, decimal places, grouping, percent and per-mille, exponents, and a separate picture for negative numbers.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Formatting numbers](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-format-number)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:format-number(
  $value as xs:numeric?,
  $picture as xs:string,
  $options as (xs:string | map(*))? := {}
) as xs:string
```

## When to use it

Use it for amounts and statistics in reports. In the picture `0` is a digit that is always shown, `#` a digit shown only when needed, and the value is rounded half-to-even to the places the picture has. Change the separators with the options map, as for European amounts: `{ "decimal-separator": ",", "grouping-separator": "." }`.

For whole numbers in words, Roman numerals or another base, use `format-integer` instead.

## Examples

### Two decimal places and thousands separators

```xquery
format-number(1234.5, "#,##0.00"), format-number(12, "00000")
```

sxml prints:

```text
"1,234.50"
"00012"
```

### Percentages, and a picture for negative numbers

```xquery
format-number(0.256, "0.0%"), format-number(-3.5, "0.0;(0.0)")
```

sxml prints:

```text
"25.6%"
"(3.5)"
```

### Other separators, through the options map

```xquery
format-number(1234.5, "#.##0,00", { "decimal-separator": ",", "grouping-separator": "." })
```

sxml prints:

```text
"1.234,50"
```

### A marker in the picture, another character in the output

```xquery
format-number(1234567.5, "#,##0.00", { "grouping-separator": ",:’" })
```

sxml prints:

```text
"1’234’567.50"
```

### Halves round to even

```xquery
format-number(2.5, "0"), format-number(3.5, "0")
```

sxml prints:

```text
"2"
"4"
```

## Notes

- The separators in the picture must be the decimal format's: with the default format, `"#.##0,00"` is not a European picture but an error (`FODF1310`). Change the separators in the options, or declare a decimal format (`declare decimal-format` in XQuery, `xsl:decimal-format` in XSLT) and pass its name as the third argument.
- The empty sequence is formatted as NaN: `format-number((), "0")` is `"NaN"`, and infinity is `"Infinity"`.

## Conformance

- **W3C QT4 test suite** (`fn-format-number`, `prod-DecimalFormatDecl`): 348 passed, 0 failed, 0 errors, 7 not run
- **The specification's examples:** 8 passed, 0 failed, 7 not run here

::: details Test suite discrepancies

- `fn-format-number/numberformat15` (XP40, fail). XPath 4.0 §3.4.1 limits the backwards-compatible numeric conversion to xs:double. The fixture supplies strings to the xs:numeric? parameter and expects the old conversion.
- `fn-format-number/numberformat38` (XP40, fail). XPath 4.0 §3.4.1 limits the backwards-compatible numeric conversion to xs:double. The fixture supplies strings to the xs:numeric? parameter and expects the old conversion.
- `fn-format-number/numberformat41` (XP40, fail). XPath 4.0 §3.4.1 limits the backwards-compatible numeric conversion to xs:double. The fixture supplies strings to the xs:numeric? parameter and expects the old conversion.
- `fn-format-number/numberformat42` (XP40, fail). XPath 4.0 §3.4.1 limits the backwards-compatible numeric conversion to xs:double. The fixture supplies strings to the xs:numeric? parameter and expects the old conversion.

:::

## See also

[fn:format-integer](/reference/fn/format-integer), [fn:round-half-to-even](/reference/fn/round-half-to-even), [fn:round](/reference/fn/round), [fn:string](/reference/fn/string)
