---
title: fn:matches
outline: [2, 3]
---

# fn:matches

<span class="ref-badge ref-complete">Complete</span>

Tests whether a string contains a match for a regular expression, with optional flags such as `i` for case-insensitive matching.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions using regular expressions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-matches)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:matches(
  $value as xs:string?,
  $pattern as xs:string,
  $flags as xs:string? := ""
) as xs:boolean
```

## When to use it

The pattern matches anywhere in the string unless you anchor it: write `^...$` to test the whole string, as in a validation. For a plain substring, `contains` is simpler and needs no escaping of `.` or `$`.

## Examples

### Anywhere, or the whole string with ^ and $

```xquery
matches("x2026-11-28x", "\d{4}-\d{2}-\d{2}"), matches("x2026-11-28x", "^\d{4}-\d{2}-\d{2}$")
```

sxml prints:

```text
true()
false()
```

### Flags: i ignores case, q takes the pattern literally

```xquery
matches("Hello", "^hello$", "i"), matches("a.b", "a.b", "q"), matches("axb", "a.b", "q")
```

sxml prints:

```text
true()
true()
false()
```

### Filtering elements by their text

With this document as the context item:

```xml
<contacts><email>ann@example.org</email><email>not an address</email></contacts>
```

```xquery
//email[matches(., "^[^@\s]+@[^@\s]+$")] ! string()
```

sxml prints:

```text
"ann@example.org"
```

```xquery
matches("a", "(")
```

raises `err:FORX0002`.

## Notes

- The flags are `s` (`.` matches a newline), `m` (`^` and `$` match at line ends), `i`, `x` (whitespace outside character classes is ignored), `q` and `c`; any other character raises `FORX0001`.
- The empty sequence is the empty string: `matches((), "a")` is false, and an empty pattern matches every string.

## Conformance

- **W3C QT4 test suite** (`fn-matches`, `fn-matches.re`): 1283 passed, 0 failed, 0 errors, 40 not run
- **The specification's examples:** 11 passed, 0 failed, 0 not run here

## See also

[fn:contains](/reference/fn/contains), [fn:replace](/reference/fn/replace), [fn:tokenize](/reference/fn/tokenize), [fn:matching-segments](/reference/fn/matching-segments), [fn:regex](/reference/fn/regex), [fn:analyze-string](/reference/fn/analyze-string)
