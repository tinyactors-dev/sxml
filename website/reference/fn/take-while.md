---
title: fn:take-while
outline: [2, 3]
---

# fn:take-while

<span class="ref-badge ref-complete">Complete</span>

Returns the leading items of a sequence for which a condition holds, stopping at the first item that fails it.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-take-while)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:take-while(
  $input as item()*,
  $predicate as fn($item as item(), $pos as xs:integer) as xs:boolean?
) as item()*
```

## When to use it

Use it to read up to a marker: the header lines before the first data row, the items before the first error. Unlike `filter`, it stops at the first failing item. Its counterpart `drop-while` returns the rest.

## Examples

```xquery
take-while((1, 2, 5, 3), fn($x) { $x lt 3 })
```

sxml prints:

```text
1
2
```

### The comment lines at the top

```xquery
take-while(("# export", "# v2", "A1,3", "# end"), starts-with(?, "#"))
```

sxml prints:

```text
"# export"
"# v2"
```

### Up to the first blank line

```xquery
take-while(tokenize("Subject: hi
From: ada

body", "
"), fn($line) { $line ne "" })
```

sxml prints:

```text
"Subject: hi"
"From: ada"
```

## Conformance

- **W3C QT4 test suite** (`fn-take-while`): 18 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here

## See also

[fn:drop-while](/reference/fn/drop-while), [fn:filter](/reference/fn/filter), [fn:index-where](/reference/fn/index-where), [fn:head](/reference/fn/head)
