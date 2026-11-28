---
title: fn:transitive-closure
outline: [2, 3]
---

# fn:transitive-closure

<span class="ref-badge ref-complete">Complete</span>

Returns every node reachable from a start node by applying a step function one or more times, in document order and without duplicates; cycles are handled.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Basic higher-order functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-transitive-closure)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:transitive-closure($node as node()?, $step as fn($node as node()) as node()*) as node()*
```

## When to use it

Use it to follow references to any depth: the parts a product needs, directly or through its sub-parts, the managers above an employee, the modules a module imports. For plain tree navigation the axes (`descendant::`, `ancestor::`) are shorter.

## Examples

### Every part a bike needs

With this document as the context item:

```xml
<parts><part id="bike" uses="frame wheel"/><part id="wheel" uses="hub spoke"/><part id="frame"/><part id="hub"/><part id="spoke"/></parts>
```

```xquery
transitive-closure(//part[@id = "bike"], fn($p) { $p/../part[@id = tokenize($p/@uses)] }) ! string(@id)
```

sxml prints:

```text
"wheel"
"frame"
"hub"
"spoke"
```

### A cycle ends; the start node is included only when it is reached again

With this document as the context item:

```xml
<g><n id="a" to="b"/><n id="b" to="a"/><n id="c" to="a"/></g>
```

```xquery
transitive-closure(//n[@id = "a"], fn($n) { $n/../n[@id = $n/@to] }) ! string(@id), transitive-closure(//n[@id = "c"], fn($n) { $n/../n[@id = $n/@to] }) ! string(@id)
```

sxml prints:

```text
"a"
"b"
"a"
"b"
```

### No step, nothing reached

```xquery
transitive-closure(<order/>, fn($n) { $n/* })
```

sxml prints:

```text

```

## Notes

- The result is in document order, not in the order the steps found the nodes.

## Conformance

- **W3C QT4 test suite** (`fn-transitive-closure`): 11 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:while-do](/reference/fn/while-do), [fn:do-until](/reference/fn/do-until), [fn:id](/reference/fn/id)
