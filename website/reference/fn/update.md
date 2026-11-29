---
title: fn:update
outline: [2, 3]
---

# fn:update

<span class="ref-badge ref-complete">Complete</span>

Returns an updated copy of an XML tree or JNode, map or array. A selector chooses attributes and descendants of the supplied node, or JNodes within a map or array, to update.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Updating nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-update)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:update(
  $value as (node() | map(*) | array(*)),
  $select as fn($node as node()) as node()*,
  $actions as map(enum('delete', 'replace', 'replace-value', 'rename', 'insert-before', 'insert-after'), item()*)
) as (node() | map(*) | array(*))
```

## When to use it

Supply one or more actions in a map with keys `delete`, `replace`, `replace-value`, `rename`, `insert-before` or `insert-after`. An action can take a literal operand or a function. That function receives a detached copy of the selected node with its descendant updates already applied. The supplied value retains its original contents.

## Examples

### Double a map entry's value

```xquery
update({ 'price': 39 }, fn { .//price }, { 'replace-value': fn { . * 2 } })
```

sxml prints:

```text
{"price":78}
```

### Replace an element's text while retaining its attributes

```xquery
update(<item><price cur="EUR">39</price></item>, fn { ./price }, { 'replace-value': fn { . * 2 } })
```

sxml prints:

```text
<item><price cur="EUR">78</price></item>
```

### Read the updated child from a detached copy

```xquery
update(<a><x><x>1</x></x></a>, fn { .//x }, { 'replace-value': fn { if (empty(parent::node())) then string(.) || 'x' else error() } })
```

sxml prints:

```text
<a><x>1xx</x></a>
```

## Conformance

- **Test suite:** no test set is named for this function
- **The specification's examples:** 25 passed, 0 failed, 0 not run here

## See also

[fn:jtree](/reference/fn/jtree), [fn:jkey](/reference/fn/jkey), [fn:jvalue](/reference/fn/jvalue), [map:put](/reference/map/put), [array:put](/reference/array/put)
