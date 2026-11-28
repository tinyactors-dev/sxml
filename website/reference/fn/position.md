---
title: fn:position
outline: [2, 3]
---

# fn:position

<span class="ref-badge ref-complete">Complete</span>

Returns the position, counted from 1, of the context item in the sequence being processed: inside a predicate, after `!`, or in an `xsl:for-each` or `xsl:apply-templates`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing the context](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-position)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:position() as xs:integer
```

## When to use it

Use it to number items or to select by position range, as in `$rows[position() le 10]`. A plain number in a predicate, `$rows[3]`, is short for `[position() = 3]`.

## Examples

### Numbering the items

```xquery
("apple", "pear") ! (position() || ". " || .)
```

sxml prints:

```text
"1. apple"
"2. pear"
```

### All but the first

```xquery
(10, 20, 30)[position() gt 1]
```

sxml prints:

```text
20
30
```

### Position among the selected nodes

With this document as the context item:

```xml
<list><item>a</item><note/><item>b</item></list>
```

```xquery
/list/item ! position()
```

sxml prints:

```text
1
2
```

### No focus, no position

```xquery
position()
```

raises `err:XPDY0002`.

## Notes

- In a FLWOR expression `position()` is not the loop counter; bind one with `for $x at $i in ...`.

## Conformance

- **W3C QT4 test suite** (`fn-position`): 67 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:last](/reference/fn/last), [fn:index-of](/reference/fn/index-of), [fn:subsequence](/reference/fn/subsequence)
