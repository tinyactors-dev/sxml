---
title: fn:codepoint-equal
outline: [2, 3]
---

# fn:codepoint-equal

<span class="ref-badge ref-complete">Complete</span>

Compares two strings character by character, by Unicode codepoint, ignoring the default collation; returns the empty sequence when either argument is empty.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Comparison of strings](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-codepoint-equal)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:codepoint-equal($value1 as xs:string?, $value2 as xs:string?) as xs:boolean?
```

## When to use it

Use it where equality must be exact whatever collation is in force, for example when comparing identifiers or keys in a module that declares a case-insensitive default collation. With the codepoint collation as the default, `eq` gives the same answer.

## Examples

### Exact, case-sensitive comparison

```xquery
codepoint-equal("abc", "abc"), codepoint-equal("abc", "ABC")
```

sxml prints:

```text
true()
false()
```

### Canonically equivalent is not equal

```xquery
codepoint-equal("é", normalize-unicode("é", "NFD"))
```

sxml prints:

```text
false()
```

### An empty argument gives no answer

```xquery
codepoint-equal((), "abc")
```

sxml prints:

```text

```

## Notes

- The result is `()`, not `false()`, when an argument is empty; wrap the call in `boolean()` or test with `= true()` if you need a boolean.

## Conformance

- **W3C QT4 test suite** (`fn-codepoint-equal`): 36 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:compare](/reference/fn/compare), [fn:deep-equal](/reference/fn/deep-equal), [fn:normalize-unicode](/reference/fn/normalize-unicode), [fn:collation](/reference/fn/collation)
