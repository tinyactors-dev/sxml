---
title: fn:compare
outline: [2, 3]
---

# fn:compare

<span class="ref-badge ref-complete">Complete</span>

Orders two atomic values: returns -1, 0 or 1 as the first is less than, equal to or greater than the second. Strings are compared with a collation, numbers by value, and `()` on either side gives `()`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-compare)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:compare(
  $value1 as xs:anyAtomicType?,
  $value2 as xs:anyAtomicType?,
  $collation as xs:string? := fn:default-collation()
) as xs:integer?
```

## When to use it

Use it where you need the three-way answer, typically in a comparator for `sort-with`. For a yes/no test the operators `lt`, `eq` and `gt` are shorter. Pass a collation as the third argument to compare strings by other rules than codepoints.

## Examples

```xquery
compare("apple", "banana"), compare("b", "a"), compare("a", "a")
```

sxml prints:

```text
-1
1
0
```

### Numbers by value, strings character by character

```xquery
compare(3, 10), compare("3", "10")
```

sxml prints:

```text
-1
1
```

### A case-insensitive collation

```xquery
compare("a", "B"), compare("a", "B", "http://www.w3.org/2005/xpath-functions/collation/html-ascii-case-insensitive")
```

sxml prints:

```text
1
-1
```

### Values of different kinds cannot be ordered

```xquery
compare(1, "a")
```

raises `err:XPTY0004`.

## Notes

- The default collation compares by Unicode codepoint, so every upper-case ASCII letter sorts before every lower-case one.
- Unlike `lt`, it gives a total order on numbers: `NaN` is equal to itself and less than every other number, so `compare(xs:double("NaN"), 1)` is -1.

## Conformance

- **W3C QT4 test suite** (`fn-compare`, `op-anyURI-equal`, `op-anyURI-greater-than`, `op-anyURI-less-than`, `op-string-equal`, `op-string-greater-than`, `op-string-less-than`): 308 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 25 passed, 0 failed, 1 not run here

## See also

[fn:sort-with](/reference/fn/sort-with), [fn:atomic-equal](/reference/fn/atomic-equal), [fn:codepoint-equal](/reference/fn/codepoint-equal), [fn:collation](/reference/fn/collation)
