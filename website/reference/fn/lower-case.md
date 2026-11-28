---
title: fn:lower-case
outline: [2, 3]
---

# fn:lower-case

<span class="ref-badge ref-complete">Complete</span>

Converts every letter of a string to lower case with Unicode's full case mappings, independent of language.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-lower-case)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:lower-case($value as xs:string?) as xs:string
```

## When to use it

Use it to normalize identifiers that are case-insensitive by convention, such as e-mail domains, HTML element names or map keys. To compare two strings ignoring case, a collation says it directly: `compare($a, $b, collation({ "strength": "secondary" }))`.

## Examples

### Accented capitals too

```xquery
lower-case("ÀÉÎ Order")
```

sxml prints:

```text
"àéî order"
```

### A case-insensitive match

With this document as the context item:

```xml
<users><user email="Ada@Example.COM"/><user email="bob@example.com"/></users>
```

```xquery
//user[lower-case(@email) = "ada@example.com"] => count()
```

sxml prints:

```text
1
```

### A mapping may lengthen the string

```xquery
string-to-codepoints(lower-case("İ"))
```

sxml prints:

```text
105
775
```

## Notes

- The empty sequence gives `""`; a number or other non-string value is a type error, so write `lower-case(string($n))`.

## Conformance

- **W3C QT4 test suite** (`fn-lower-case`): 27 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:upper-case](/reference/fn/upper-case), [fn:translate](/reference/fn/translate), [fn:compare](/reference/fn/compare), [fn:collation-key](/reference/fn/collation-key)
