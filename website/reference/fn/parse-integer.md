---
title: fn:parse-integer
outline: [2, 3]
---

# fn:parse-integer

<span class="ref-badge ref-complete">Complete</span>

Reads an integer written in any base from 2 to 36, such as hexadecimal or binary, ignoring whitespace and underscores anywhere in the text.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Parsing numbers](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-integer)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-integer($value as xs:string?, $radix as xs:integer? := 10) as xs:integer?
```

## When to use it

Use it for hexadecimal colour codes, octal permissions, binary flags or numbers written with digit separators (`1_000_000`). For plain decimal text, `xs:integer(...)` does the same but refuses whitespace and underscores inside the number.

## Examples

### Other bases

```xquery
parse-integer("ff", 16), parse-integer("377", 8), parse-integer("101", 2)
```

sxml prints:

```text
255
255
5
```

### Spaces and underscores are ignored, a sign is allowed

```xquery
parse-integer(" 1 000 000 "), parse-integer("-FFFF_FFFF", 16)
```

sxml prints:

```text
1000000
-4294967295
```

### A prefix such as 0x is not a digit

```xquery
parse-integer("0x1F", 16)
```

raises `err:FORG0012`.

### Strip the prefix first

```xquery
parse-integer(substring-after("0x1F", "0x"), 16)
```

sxml prints:

```text
31
```

## Notes

- A radix outside 2 to 36 raises `FORG0011`; an empty string, a decimal point or a letter beyond the radix raises `FORG0012`. The empty sequence gives the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-parse-integer`): 47 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 11 passed, 0 failed, 0 not run here

## See also

[fn:format-integer](/reference/fn/format-integer), [fn:number](/reference/fn/number)
