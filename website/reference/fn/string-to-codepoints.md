---
title: fn:string-to-codepoints
outline: [2, 3]
---

# fn:string-to-codepoints

<span class="ref-badge ref-complete">Complete</span>

Returns the Unicode codepoint of each character of a string, as a sequence of integers.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-string-to-codepoints)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:string-to-codepoints($value as xs:string?) as xs:integer*
```

## When to use it

Use it to inspect characters by number: to find control characters, test whether text is ASCII, or compute on characters together with `codepoints-to-string`.

## Examples

### One integer per character

```xquery
string-to-codepoints("Héllo")
```

sxml prints:

```text
72
233
108
108
111
```

### Characters outside the Basic Multilingual Plane are one codepoint

```xquery
string-to-codepoints("😀")
```

sxml prints:

```text
128512
```

### Is it ASCII?

```xquery
every $c in string-to-codepoints("naïve") satisfies $c lt 128
```

sxml prints:

```text
false()
```

## Notes

- The empty string and the empty sequence both give the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-string-to-codepoints`): 44 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:codepoints-to-string](/reference/fn/codepoints-to-string), [fn:characters](/reference/fn/characters), [fn:char](/reference/fn/char)
