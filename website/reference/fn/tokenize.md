---
title: fn:tokenize
outline: [2, 3]
---

# fn:tokenize

<span class="ref-badge ref-complete">Complete</span>

Splits a string into a sequence of strings at each match of a regular expression; with no pattern, it splits at runs of whitespace and ignores leading and trailing whitespace.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions using regular expressions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-tokenize)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:tokenize(
  $value as xs:string?,
  $pattern as xs:string? := (),
  $flags as xs:string? := ""
) as xs:string*
```

## When to use it

Use it to read lists from text: comma-separated values, words, or lines (`tokenize($text, "\r?\n")`). For a separator that is a fixed string with regex characters such as `.` or `|`, pass the `q` flag.

## Examples

### Whitespace, the one-argument form

```xquery
tokenize("  red  green blue ")
```

sxml prints:

```text
"red"
"green"
"blue"
```

### A separator keeps empty fields

```xquery
tokenize("a,b,,c", ","), tokenize("a, b,c", ",\s*")
```

sxml prints:

```text
"a"
"b"
""
"c"
"a"
"b"
"c"
```

### A literal separator with the q flag

```xquery
tokenize("1.2.3", ".", "q")
```

sxml prints:

```text
"1"
"2"
"3"
```

### A separator at an end gives an empty token

```xquery
tokenize("a,b,", ",")
```

sxml prints:

```text
"a"
"b"
""
```

## Notes

- The empty string gives the empty sequence, not one empty string: `tokenize("", ",")` is `()`.
- A pattern that matches the empty string splits between characters: `tokenize("abc", "")` is `"a", "b", "c"`, the same as `characters("abc")`.

## Conformance

- **W3C QT4 test suite** (`fn-tokenize`): 73 passed, 0 failed, 0 errors, 6 not run
- **The specification's examples:** 8 passed, 0 failed, 0 not run here

## See also

[fn:characters](/reference/fn/characters), [fn:string-join](/reference/fn/string-join), [fn:matching-segments](/reference/fn/matching-segments), [fn:analyze-string](/reference/fn/analyze-string), [fn:replace](/reference/fn/replace)
