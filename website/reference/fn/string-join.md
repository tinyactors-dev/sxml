---
title: fn:string-join
outline: [2, 3]
---

# fn:string-join

<span class="ref-badge ref-complete">Complete</span>

Joins the items of a sequence into one string, converting each to a string and putting the separator, if one is given, between neighbours.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-string-join)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:string-join($values as xs:anyAtomicType*, $separator as xs:string? := "") as xs:string
```

## When to use it

It is the usual way to turn a list into text: comma-separated values, a path from its steps, a line of a report. Without a separator the items are run together.

## Examples

### With and without a separator

```xquery
string-join(("a", "b", "c"), ", "), string-join(("a", "b", "c"))
```

sxml prints:

```text
"a, b, c"
"abc"
```

### Numbers are converted

```xquery
string-join(1 to 5, "+") || "=" || sum(1 to 5)
```

sxml prints:

```text
"1+2+3+4+5=15"
```

### The text of several nodes

With this document as the context item:

```xml
<tags><tag>xml</tag><tag>xpath</tag><tag>xslt</tag></tags>
```

```xquery
string-join(//tag, " | ")
```

sxml prints:

```text
"xml | xpath | xslt"
```

### Nothing to join

```xquery
string-join((), ", ")
```

sxml prints:

```text
""
```

## Notes

- The separator must be a string; `string-join($items, 1)` is a type error. Write `string-join($items, "1")` or `string(1)`.

## Conformance

- **W3C QT4 test suite** (`fn-string-join`): 45 passed, 0 failed, 0 errors, 3 not run
- **The specification's examples:** 7 passed, 0 failed, 0 not run here

## See also

[fn:concat](/reference/fn/concat), [fn:tokenize](/reference/fn/tokenize), [fn:string](/reference/fn/string)
