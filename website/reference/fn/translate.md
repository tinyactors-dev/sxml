---
title: fn:translate
outline: [2, 3]
---

# fn:translate

<span class="ref-badge ref-complete">Complete</span>

Replaces characters one for one: each character of the second argument is replaced by the character at the same position in the third, or removed when the third is shorter.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-translate)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:translate(
  $value as xs:string?,
  $replace as xs:string,
  $with as xs:string
) as xs:string
```

## When to use it

Use it for character-level substitution and deletion, such as changing a separator or stripping punctuation. For replacing words or patterns, use `replace`; for case, `upper-case` and `lower-case`.

## Examples

### Swap a separator

```xquery
translate("2026-11-28", "-", "/")
```

sxml prints:

```text
"2026/11/28"
```

### Characters without a partner are removed

```xquery
translate("(030) 123-456", "()- ", "")
```

sxml prints:

```text
"030123456"
```

### Mapping and removing at once

```xquery
translate("--aaa--", "abc-", "ABC")
```

sxml prints:

```text
"AAA"
```

## Notes

- A character repeated in the second argument uses its first position: `translate("aa", "aa", "xy")` is "xx".
- It works on single codepoints; it cannot turn "ß" into "ss" or replace a substring. Extra characters in the third argument are ignored.

## Conformance

- **W3C QT4 test suite** (`fn-translate`): 44 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:replace](/reference/fn/replace), [fn:upper-case](/reference/fn/upper-case), [fn:lower-case](/reference/fn/lower-case), [fn:normalize-unicode](/reference/fn/normalize-unicode)
