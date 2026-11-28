---
title: fn:char
outline: [2, 3]
---

# fn:char

<span class="ref-badge ref-complete">Complete</span>

Returns the character for a codepoint, an HTML5 entity name such as `"nbsp"` or `"eacute"`, or one of the escapes `\n`, `\r`, `\t`, `\b` and `\f`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-char)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:char($value as (xs:string | xs:integer)) as xs:string
```

## When to use it

Use it to write invisible or hard-to-type characters readably, in a way that works the same in XPath, XQuery and XSLT: `char("\t")` instead of `codepoints-to-string(9)` or `&#9;`, which XPath does not understand.

## Examples

### By name, by escape, by codepoint

```xquery
char("eacute"), char("\t") => string-to-codepoints(), char(0x20AC)
```

sxml prints:

```text
"é"
9
"€"
```

### A tab-separated line

```xquery
string-join(("id", "name", "price"), char("\t")) => string-length()
```

sxml prints:

```text
13
```

### Some names stand for more than one codepoint

```xquery
char("NotEqualTilde") => string-to-codepoints()
```

sxml prints:

```text
8770
824
```

## Notes

- Entity names are case-sensitive and written without `&` and `;`: `char("Eacute")` is "É", `char("eacute")` is "é".
- Only the five escapes are recognized; `char("A")` or `char("#x41")` is an error. Use a codepoint, `char(0x41)`, instead.

## Conformance

- **W3C QT4 test suite** (`fn-char`): 48 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here
- **Declared type:** parameter $value: the specification declares (xs:string | xs:integer), sxml (xs:string | xs:positiveInteger)

## See also

[fn:codepoints-to-string](/reference/fn/codepoints-to-string), [fn:string-to-codepoints](/reference/fn/string-to-codepoints), [fn:characters](/reference/fn/characters)
