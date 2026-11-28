---
title: fn:drop-while
outline: [2, 3]
---

# fn:drop-while

<span class="ref-badge ref-complete">Complete</span>

Skips the leading items of a sequence for which a condition holds and returns the rest, from the first item that fails it.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-drop-while)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:drop-while(
  $input as item()*,
  $predicate as fn($item as item(), $pos as xs:integer) as xs:boolean?
) as item()*
```

## When to use it

Use it to skip a header or a run of blank lines. Unlike `filter`, it stops testing at the first failing item, so later items that match are kept. Its counterpart `take-while` returns the part this function drops.

## Examples

```xquery
drop-while((1, 2, 5, 3), fn($x) { $x lt 3 })
```

sxml prints:

```text
5
3
```

### Skipping comment lines at the top

```xquery
drop-while(("# export", "# v2", "A1,3", "# end"), starts-with(?, "#"))
```

sxml prints:

```text
"A1,3"
"# end"
```

### By position

```xquery
drop-while(10 to 15, fn($x, $pos) { $pos le 3 })
```

sxml prints:

```text
13
14
15
```

## Conformance

- **W3C QT4 test suite** (`fn-drop-while`): 18 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 0 not run here

## See also

[fn:take-while](/reference/fn/take-while), [fn:filter](/reference/fn/filter), [fn:index-where](/reference/fn/index-where), [fn:subsequence](/reference/fn/subsequence)
