---
title: fn:normalize-unicode
outline: [2, 3]
---

# fn:normalize-unicode

<span class="ref-badge ref-complete">Complete</span>

Rewrites a string into a Unicode normalization form (NFC by default, or NFD, NFKC, NFKD, FULLY-NORMALIZED), so that text that looks the same is made of the same codepoints.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-normalize-unicode)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:normalize-unicode($value as xs:string?, $form as xs:string? := "NFC") as xs:string
```

## When to use it

Normalize both sides before comparing or using text as a key when it may come from different sources: "é" can be one codepoint or "e" followed by a combining accent, and `eq` tells them apart. NFKC also folds compatibility characters such as ligatures and circled digits, which suits search but loses formatting.

## Examples

### Composed and decomposed forms

```xquery
let $decomposed := "e" || char(0x301)
return ("é" eq $decomposed, "é" eq normalize-unicode($decomposed))
```

sxml prints:

```text
false()
true()
```

### NFD splits accents off

```xquery
string-length(normalize-unicode("é", "NFD"))
```

sxml prints:

```text
2
```

### Compatibility forms

```xquery
normalize-unicode("ﬁle ①", "NFKC")
```

sxml prints:

```text
"file 1"
```

### An unknown form

```xquery
normalize-unicode("x", "NFX")
```

raises `err:FOCH0003`.

## Notes

- The form name is case-insensitive and trimmed (`" nfd "` works); the empty string leaves the value unchanged.

## Conformance

- **W3C QT4 test suite** (`fn-normalize-unicode`): 44 passed, 0 failed, 0 errors, 6 not run

## See also

[fn:codepoint-equal](/reference/fn/codepoint-equal), [fn:string-length](/reference/fn/string-length), [fn:graphemes](/reference/fn/graphemes), [fn:collation](/reference/fn/collation)
