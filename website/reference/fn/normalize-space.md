---
title: fn:normalize-space
outline: [2, 3]
---

# fn:normalize-space

<span class="ref-badge ref-complete">Complete</span>

Removes leading and trailing whitespace and collapses every inner run of spaces, tabs and line breaks to a single space.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on string values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-normalize-space)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:normalize-space($value as xs:anyAtomicType? := fn:string(.)) as xs:string
```

## When to use it

Use it to compare or display text taken from indented XML, where line breaks and indentation are not part of the meaning. To strip the ends only and keep inner spacing, use `trim-space`.

## Examples

### Inner runs collapse

```xquery
normalize-space("  Albert
    Camus  ")
```

sxml prints:

```text
"Albert Camus"
```

### Comparing indented content

With this document as the context item:

```xml
<title>
    The Plague
  </title>
```

```xquery
normalize-space(/title) = "The Plague", /title = "The Plague"
```

sxml prints:

```text
true()
false()
```

### The context item by default

With this document as the context item:

```xml
<list><item> a </item><item>   </item><item>b</item></list>
```

```xquery
//item[normalize-space()] ! normalize-space()
```

sxml prints:

```text
"a"
"b"
```

## Notes

- Only space, tab, carriage return and line feed count as whitespace; a non-breaking space (`char("nbsp")`) is kept.

## Conformance

- **W3C QT4 test suite** (`fn-normalize-space`): 46 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:trim-space](/reference/fn/trim-space), [fn:normalize-unicode](/reference/fn/normalize-unicode), [fn:tokenize](/reference/fn/tokenize), [fn:replace](/reference/fn/replace)
