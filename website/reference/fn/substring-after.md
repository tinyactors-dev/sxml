---
title: fn:substring-after
outline: [2, 3]
---

# fn:substring-after

<span class="ref-badge ref-complete">Complete</span>

Returns the part of a string after the first occurrence of a separator, or `""` when the separator does not occur.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions based on substring matching](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-substring-after)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:substring-after(
  $value as xs:string?,
  $substring as xs:string?,
  $collation as xs:string? := fn:default-collation()
) as xs:string
```

## When to use it

Use it to drop a known prefix or the first field of a value: the domain of an e-mail address, the value of a `key=value` pair. To cut after the last occurrence, use `substring-after-last`.

## Examples

### After the first separator

```xquery
substring-after("ada@example.com", "@"), substring-after("a=b=c", "=")
```

sxml prints:

```text
"example.com"
"b=c"
```

### No separator, nothing

```xquery
substring-after("abc", "x")
```

sxml prints:

```text
""
```

### The values of key=value pairs

```xquery
("lang=de", "unit=kg") ! substring-after(., "=")
```

sxml prints:

```text
"de"
"kg"
```

## Notes

- A missing separator gives `""`, not the whole string; with an empty separator the whole string is returned.

## Conformance

- **W3C QT4 test suite** (`fn-substring-after`): 60 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:substring-before](/reference/fn/substring-before), [fn:substring-after-last](/reference/fn/substring-after-last), [fn:tokenize](/reference/fn/tokenize), [fn:substring](/reference/fn/substring)
