---
title: fn:sort-with
outline: [2, 3]
---

# fn:sort-with

<span class="ref-badge ref-partial">Partial</span> <span class="ref-badge ref-undocumented">Not documented yet</span>

> Sorts a supplied sequence, according to the order induced by the supplied comparator functions.
>
> — the summary in [F&O 4.0](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-sort-with)

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-sort-with)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:sort-with(
  $input as item()*,
  $comparators as (fn($item1 as item(), $item2 as item()) as xs:integer)+
) as item()*
```

## Conformance

- **W3C QT4 test suite** (`fn-sort-with`): 24 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 1 failed, 0 not run here

::: details The specification's examples that fail
```xquery
let $persons := <persons>
  <person name='Josipa' age='8'/>
  <person name='Jade' age='6'/>
  <person name='Jie' age='8'/>
</persons>
return sort-with($persons/person, (
  fn($a, $b) { compare($a/@age, $b/@age) },
  fn($a, $b) { compare($a/@name, $b/@name) }
))
```

The specification expects:

```text
<person name="Jade" age="6"/>
<person name="Jie" age="8"/>
<person name="Josipa" age="8"/>
```

sxml gives:

```text
example.xq:14:1: err:XPST0003: The text is not valid XQuery 4.0 syntax (XQuery 4.0, Appendix A)
```

:::
