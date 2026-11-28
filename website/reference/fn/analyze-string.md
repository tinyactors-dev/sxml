---
title: fn:analyze-string
outline: [2, 3]
---

# fn:analyze-string

<span class="ref-badge ref-partial">Partial</span>

Splits a string by a regular expression into an `fn:analyze-string-result` element whose `fn:match` and `fn:non-match` children cover the whole string in order, with each captured group as an `fn:group nr="N"` element.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions using regular expressions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-analyze-string)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:analyze-string(
  $value as xs:string?,
  $pattern as xs:string,
  $flags as xs:string? := ""
) as element(fn:analyze-string-result)
```

## When to use it

Reach for it when you need the text around the matches as well as the matches, or the captured groups as nodes, for example to mark up a string. For the matches alone, `tokenize` or `replace` are shorter.

## Examples

### Captured groups as elements

```xquery
analyze-string("2026-11-28", "(\d+)-(\d+)-(\d+)")
```

sxml prints:

```text
<analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions"><match><group nr="1">2026</group>-<group nr="2">11</group>-<group nr="3">28</group></match></analyze-string-result>
```

### Reading the parts with path expressions

```xquery
analyze-string("a1b22c", "\d+")/fn:match ! string()
```

sxml prints:

```text
"1"
"22"
```

### Flags work as in fn:matches

```xquery
count(analyze-string("Cat cat CAT", "cat", "i")/fn:match)
```

sxml prints:

```text
3
```

## Notes

- The result elements are in the `fn` namespace (`http://www.w3.org/2005/xpath-functions`), so a path into them needs the prefix: `/fn:match`, not `/match`.
- `string()` of the result is the input again: matches and non-matches together hold every character exactly once.

## Conformance

- **W3C QT4 test suite** (`fn-analyze-string`): 41 passed, 7 failed, 0 errors, 1 not run
- **The specification's examples:** 2 passed, 4 failed, 0 not run here

::: details The specification's examples that fail
```xquery
analyze-string("The cat sat on the mat.", "\w+")
```

The specification expects:

```text
<analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions">
  <match>The</match>
  <non-match> </non-match>
  <match>cat</match>
  <non-match> </non-match>
  <match>sat</match>
  <non-match> </non-match>
  <match>on</match>
  <non-match> </non-match>
  <match>the</match>
  <non-match> </non-match>
  <match>mat</match>
  <non-match>.</non-match>
</analyze-string-result>
```

sxml gives:

```text
FAIL <analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions"><match>The</match><non-match> </non-match><match>cat</match><non-match> </non-match><match>sat</match><non-match> </non-match><match>on</match><non-match> </non-match><match>the</match><non-match> </non-match><match>mat</match><non-match>.</non-match></analyze-string-result> <> <analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions"><match>The</match><non-match/><match>cat</match><non-match/><match>sat</match><non-match/><match>on</match><non-match/><match>the</match><non-match/><match>mat</match><non-matc
```

```xquery
analyze-string("A1,C15,,D24, X50,", "([A-Z])([0-9]+)")
```

The specification expects:

```text
<analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions">
  <match>
    <group nr="1">A</group>
    <group nr="2">1</group>
  </match>
  <non-match>,</non-match>
  <match>
    <group nr="1">C</group>
    <group nr="2">15</group>
  </match>
  <non-match>,,</non-match>
  <match>
    <group nr="1">D</group>
    <group nr="2">24</group>
  </match>
  <non-match>, </non-match>
  <match>
    <group nr="1">X</group>
    <group nr="2">50</group>
  </match>
  <non-match>,</non-match>
</analyze-string-result>
```

sxml gives:

```text
FAIL <analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions"><match><group nr="1">A</group><group nr="2">1</group></match><non-match>,</non-match><match><group nr="1">C</group><group nr="2">15</group></match><non-match>,,</non-match><match><group nr="1">D</group><group nr="2">24</group></match><non-match>, </non-match><match><group nr="1">X</group><group nr="2">50</group></match><non-match>,</non-match></analyze-string-result> <> <analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions"><match><group nr="1">A</group><group nr="2">1</group></match><non-match>,</non-mat
```

```xquery
analyze-string("Chapter 5", "(Chapter|Appendix)(?=\s+([0-9]+))")
```

The specification expects:

```text
<analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions">
  <match>
    <group nr="1">Chapter</group>
    <lookahead-group nr="2" value="5" position="9"/>
  </match>
  <non-match> 5</non-match>  
</analyze-string-result>
```

sxml gives:

```text
FAIL <analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions"><match><group nr="1">Chapter</group><lookahead-group nr="2" value="5" position="9"/></match><non-match> 5</non-match></analyze-string-result> <> <analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions"><match><group nr="1">Chapter</group><lookahead-group nr="2" value="5" position="9"/></match><non-match> 5</non-match></analyze-string-result>
```

```xquery
analyze-string("There we go", "\b(?=(\w+))")
```

The specification expects:

```text
<analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions">
  <match><lookahead-group nr="1" value="There" position="1"/></match>
  <non-match>There </non-match>
  <match><lookahead-group nr="1" value="we" position="7"/></match>
  <non-match>we </non-match>
  <match><lookahead-group nr="1" value="go" position="10"/></match>
  <non-match>go</non-match>
</analyze-string-result>
```

sxml gives:

```text
FAIL <analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions"><match><lookahead-group nr="1" value="There" position="1"/></match><non-match>There </non-match><match><lookahead-group nr="1" value="we" position="7"/></match><non-match>we </non-match><match><lookahead-group nr="1" value="go" position="10"/></match><non-match>go</non-match></analyze-string-result> <> <analyze-string-result xmlns="http://www.w3.org/2005/xpath-functions"><match><lookahead-group nr="1" value="There" position="1"/></match><non-match>There </non-match><match><lookahead-group nr="1" value="we" position="7"/
```

:::

## See also

[fn:matches](/reference/fn/matches), [fn:tokenize](/reference/fn/tokenize), [fn:replace](/reference/fn/replace), [fn:matching-segments](/reference/fn/matching-segments)
