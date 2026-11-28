---
title: fn:replace
outline: [2, 3]
---

# fn:replace

<span class="ref-badge ref-partial">Partial</span>

Replaces every match of a regular expression in a string, either with a replacement string that can refer to captured groups (`$1`, `$<name>`) or with the result of a function called for each match.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions using regular expressions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-replace)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:replace(
  $value as xs:string?,
  $pattern as xs:string,
  $replacement as (xs:string | fn($match as xs:untypedAtomic, $groups as map((xs:integer | xs:string), xs:untypedAtomic)) as item()?)? := "",
  $flags as xs:string? := ""
) as xs:string
```

## When to use it

Use a replacement string to rearrange text, `"$3.$2.$1"`, and a function when the replacement must be computed, as in renumbering or changing case. For replacing single characters one for one, `translate` is simpler.

## Examples

### Rearranging captured groups

```xquery
replace("2026-11-28", "(\d+)-(\d+)-(\d+)", "$3.$2.$1")
```

sxml prints:

```text
"28.11.2026"
```

### Named groups

```xquery
replace("2026-11-28", "(?<y>\d+)-(?<m>\d+)-(?<d>\d+)", "$<d>/$<m>/$<y>")
```

sxml prints:

```text
"28/11/2026"
```

### A function computes each replacement

```xquery
replace("hello world", "(\w)(\w*)", fn($match, $groups) { upper-case($groups(1)) || $groups(2) })
```

sxml prints:

```text
"Hello World"
```

### A dot matches any character: escape it, or use the q flag

```xquery
replace("a.b.c", ".", "-"), replace("a.b.c", "\.", "-"), replace("a.b.c", ".", "-", "q")
```

sxml prints:

```text
"-----"
"a-b-c"
"a-b-c"
```

### A literal $ in the replacement must be escaped

```xquery
replace("price: 5", ": ", ": $")
```

raises `err:FORX0004`.

## Where sxml differs from the specification

F&O 4.0 gives `$replacement` the default `""`, so `replace("abc", "b")` removes the matches and returns `"ac"`. sxml has no two-argument form yet: pass `""` explicitly.

```xquery
replace("abc", "b")
```

sxml today raises `err:XPST0017`.

## Notes

- In a replacement string `$` and `\` are special: write `\$` and `\\` for the characters themselves, or pass the `q` flag, which makes both the pattern and the replacement literal.

## Conformance

- **W3C QT4 test suite** (`fn-replace`): 188 passed, 0 failed, 0 errors, 10 not run
- **The specification's examples:** 16 passed, 0 failed, 0 not run here
- **Signature differs:** arities: the specification has 2, 3, 4, sxml 3, 4

## See also

[fn:translate](/reference/fn/translate), [fn:matches](/reference/fn/matches), [fn:tokenize](/reference/fn/tokenize), [fn:analyze-string](/reference/fn/analyze-string), [fn:regex](/reference/fn/regex)
