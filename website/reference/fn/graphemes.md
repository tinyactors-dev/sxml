---
title: fn:graphemes
outline: [2, 3]
---

# fn:graphemes

<span class="ref-badge ref-complete">Complete</span>

Splits a string into its user-perceived characters (extended grapheme clusters of Unicode UAX #29): a letter with its combining accents, an emoji with its modifiers, a flag, or CR LF each stay one string.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-graphemes)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:graphemes($value as xs:string?) as xs:string*
```

## When to use it

Use it when the result is shown to people: truncating a title for display, counting characters a user typed, reversing text. Cutting with `substring` or `characters` can separate an accent from its letter or split a flag in two.

## Examples

### A combining accent stays with its letter

```xquery
graphemes("e" || char(0x301) || "x") ! string-length(.)
```

sxml prints:

```text
2
1
```

### Flags and skin tones

```xquery
count(graphemes("🇩🇪🇫🇷")), string-length("🇩🇪🇫🇷"), count(graphemes("👍🏽"))
```

sxml prints:

```text
2
4
1
```

### Truncating for display

```xquery
subsequence(graphemes("Cafe" || char(0x301) || " au lait"), 1, 4) => string-join()
```

sxml prints:

```text
"Café"
```

## Notes

- The empty string and the empty sequence both give the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-graphemes`): 1189 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:characters](/reference/fn/characters), [fn:string-length](/reference/fn/string-length), [fn:substring](/reference/fn/substring), [fn:normalize-unicode](/reference/fn/normalize-unicode)
