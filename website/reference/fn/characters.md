---
title: fn:characters
outline: [2, 3]
---

# fn:characters

<span class="ref-badge ref-complete">Complete</span>

Splits a string into a sequence of one-character strings, one per Unicode codepoint.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-characters)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:characters($value as xs:string?) as xs:string*
```

## When to use it

Use it to process a string character by character with the sequence functions: `reverse`, `distinct-values`, `filter`, `for-each`. For what a reader sees as one character (an accented letter written with a combining mark, an emoji with a skin tone), use `graphemes`.

## Examples

### One string per character

```xquery
characters("añb")
```

sxml prints:

```text
"a"
"ñ"
"b"
```

### Reversing a string

```xquery
characters("stressed") => reverse() => string-join()
```

sxml prints:

```text
"desserts"
```

### Codepoints, not what the eye sees

```xquery
count(characters("e" || char(0x301))), count(graphemes("e" || char(0x301)))
```

sxml prints:

```text
2
1
```

## Notes

- The empty string and the empty sequence both give the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-characters`): 12 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:graphemes](/reference/fn/graphemes), [fn:string-to-codepoints](/reference/fn/string-to-codepoints), [fn:string-length](/reference/fn/string-length), [fn:substring](/reference/fn/substring)
