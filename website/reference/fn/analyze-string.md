---
title: fn:analyze-string
outline: [2, 3]
---

# fn:analyze-string

<span class="ref-badge ref-complete">Complete</span>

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

- **W3C QT4 test suite** (`fn-analyze-string`): 42 passed, 6 failed, 0 errors, 1 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

::: details Test suite discrepancies

- `fn-analyze-string/analyzeString-031` (XQ40, fail). The assert-xml fixture contains indentation text nodes that fn:analyze-string does not generate. F&O 4.0 specifies the match and non-match text from the input.
- `fn-analyze-string/analyzeString-032` (XQ40, fail). The assert-xml fixture contains indentation text nodes that fn:analyze-string does not generate. F&O 4.0 specifies the match and non-match text from the input.
- `fn-analyze-string/analyzeString-033` (XQ40, fail). The assert-xml fixture contains indentation text nodes that fn:analyze-string does not generate. F&O 4.0 specifies the match and non-match text from the input.
- `fn-analyze-string/analyzeString-034` (XQ40, fail). The assert-xml fixture contains indentation text nodes that fn:analyze-string does not generate. F&O 4.0 specifies the match and non-match text from the input.
- `fn-analyze-string/analyzeString-035` (XQ40, fail). The assert-xml fixture contains indentation text nodes that fn:analyze-string does not generate. F&O 4.0 specifies the match and non-match text from the input.
- `fn-analyze-string/analyzeString-040` (XQ40, fail). The assert-xml fixture contains indentation text nodes that fn:analyze-string does not generate. F&O 4.0 specifies the match and non-match text from the input.

:::

## See also

[fn:matches](/reference/fn/matches), [fn:tokenize](/reference/fn/tokenize), [fn:replace](/reference/fn/replace), [fn:matching-segments](/reference/fn/matching-segments)
