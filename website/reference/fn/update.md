---
title: fn:update
outline: [2, 3]
---

# fn:update

<span class="ref-badge ref-missing">Not implemented</span>

Returns a modified copy of a node tree, map or array: the function you pass selects nodes inside it, and an actions map says what happens to each (`delete`, `replace`, `replace-value`, `rename`, `insert-before`, `insert-after`). The input itself is not changed.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Updating nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-update)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`

## Signature

```xquery
fn:update(
  $value as (node() | map(*) | array(*)),
  $select as fn($node as node()) as node()*,
  $actions as map(enum('delete', 'replace', 'replace-value', 'rename', 'insert-before', 'insert-after'), item()*)
) as (node() | map(*) | array(*))
```

## When to use it

In the specification it is the functional way to edit a tree from XPath, without XQuery Update: for example `$order => update(fn { .//price }, { "replace-value": fn { . * 2 } })` doubles every price, and maps and arrays are edited through their JNodes the same way.

sxml does not implement it yet. In XQuery, use the copy-modify expression of XQuery Update instead (`copy $c := $order modify delete node $c//draft return $c`); for maps and arrays, `map:remove`, `map:put` and `array:put`.

## Examples

### Not available in sxml yet

```xquery
empty(function-lookup(#fn:update, 3))
```

sxml prints:

```text
true()
```

### The XQuery Update equivalent for nodes works

```xquery
copy $c := <book><title>Silent Spring</title><draft/></book>
modify delete node $c/draft
return $c
```

sxml prints:

```text
<book><title>Silent Spring</title></book>
```

## Notes

- sxml does not implement `fn:update` yet: a call such as `update($order, fn { .//draft }, { "delete": () })` raises the static error `XPST0017`, and `function-lookup` finds nothing.

## Conformance

sxml does not implement this function yet: a call raises `err:XPST0017`.

- **Test suite:** no test set is named for this function
- **The specification's examples:** 0 passed, 25 failed, 0 not run here

::: details The specification's examples that fail
```xquery
{ 'title': 'Sojourner Truth', 'draft': true() }
=> update(fn { .//draft }, { 'delete': () })
```

The specification expects:

```text
{ "title": "Sojourner Truth" }
```

sxml gives:

```text
example.xq:5:4: err:XPST0017: no function with this name and arity is known
```

```xquery
[ 'Rachel Carson', 'draft', 'Silent Spring' ]
=> update(fn { *[. = 'draft'] }, { 'delete': (), 'insert-after': [ 'final' ] })
```

The specification expects:

```text
[ "Rachel Carson", "final", "Silent Spring" ]
```

sxml gives:

```text
example.xq:5:4: err:XPST0017: no function with this name and arity is known
```

```xquery
{ 'title': 'Ida Wells', 'price': 39 }
=> update(fn { .//price }, { 'replace-value': fn { . * 2 } })
```

The specification expects:

```text
{ "title": "Ida Wells", "price": 78 }
```

sxml gives:

```text
example.xq:5:4: err:XPST0017: no function with this name and arity is known
```

```xquery
{ 'books': [ 'Audre Lorde' ] }
=> update(fn { .//books }, { 'rename': 'authors' })
```

The specification expects:

```text
{ "authors": [ "Audre Lorde" ] }
```

sxml gives:

```text
example.xq:5:4: err:XPST0017: no function with this name and arity is known
```

```xquery
{ 'price': 39 }
=> update(
  fn { .//price },
  { 'rename': 'cost', 'replace-value': fn { . * 2 } }
)
```

The specification expects:

```text
{ "cost": 78 }
```

sxml gives:

```text
example.xq:5:4: err:XPST0017: no function with this name and arity is known
```

```xquery
{ 'a': 1, 'b': 2 }
=> update(fn { * }, { 'rename': fn { upper-case(jkey()) } })
```

The specification expects:

```text
{ "A": 1, "B": 2 }
```

sxml gives:

```text
example.xq:5:4: err:XPST0017: no function with this name and arity is known
```

```xquery
[ 'Vandana Shiva' ]
=> update(fn { * }, { 'replace': [ 'Vandana', 'Shiva' ] })
```

The specification expects:

```text
[ "Vandana", "Shiva" ]
```

sxml gives:

```text
example.xq:5:4: err:XPST0017: no function with this name and arity is known
```

```xquery
[ 'Vandana Shiva' ]
=> update(fn { * }, { 'replace-value': [ 'Vandana', 'Shiva' ] })
```

The specification expects:

```text
[ [ "Vandana", "Shiva" ] ]
```

sxml gives:

```text
example.xq:5:4: err:XPST0017: no function with this name and arity is known
```

```xquery
let $person := { 'name': 'Wangari Maathai' }
return update(
  $person,
  fn { .//name },
  { 'replace': { 'first': 'Wangari', 'last': 'Maathai' } }
)
```

The specification expects:

```text
{ "first": "Wangari", "last": "Maathai" }
```

sxml gives:

```text
example.xq:5:8: err:XPST0017: no function with this name and arity is known
```

```xquery
let $person := { 'name': 'Savitribai Phule' }
return update(
  $person,
  fn { .//name },
  { 'replace-value': { 'first': 'Savitribai', 'last': 'Phule' } }
)
```

The specification expects:

```text
{ "name": { "first": "Savitribai", "last": "Phule" } }
```

sxml gives:

```text
example.xq:5:8: err:XPST0017: no function with this name and arity is known
```

```xquery
{ 'node': { 'node': { 'node': 123 } } }
=> update(fn { .//node }, { 'rename': 'data' })
```

The specification expects:

```text
{ "data": { "data": { "data": 123 } } }
```

sxml gives:

```text
example.xq:5:4: err:XPST0017: no function with this name and arity is known
```

```xquery
let $book := jtree({ 'book': { 'year': 1987 } })/book
return update($book, fn { ./year }, { 'replace-value': 1988 })
! (jkey(), jvalue())
```

The specification expects:

```text
"book", { "year": 1988 }
```

sxml gives:

```text
example.xq:5:8: err:XPST0017: no function with this name and arity is known
```

```xquery
update(
  <item><price cur="EUR">39</price></item>,
  fn { ./price },
  { 'replace-value': fn { . * 2 } }
)
```

The specification expects:

```text
<item><price cur="EUR">78</price></item>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(
  <book draft="true"><title>Malala Yousafzai</title></book>,
  fn { .//@draft },
  { 'delete': () }
)
```

The specification expects:

```text
<book><title>Malala Yousafzai</title></book>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(
  <item><price cur="EUR">39</price></item>,
  fn { ./price },
  { 'replace-value': fn { . * 2 }, 'insert-after': <currency>EUR</currency> }
)
```

The specification expects:

```text
<item><price cur="EUR">78</price><currency>EUR</currency></item>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(
  <books><book id="1"><title/></book></books>,
  fn { ./book },
  { 'replace-value': 'Yosano Akiko' }
)
```

The specification expects:

```text
<books><book id="1">Yosano Akiko</book></books>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(<event days=""/>, fn { ./@days }, { 'replace-value': ('Mon', 'Tue') })
```

The specification expects:

```text
<event days="Mon Tue"/>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(
  <name><last>Parks</last></name>,
  fn { ./last },
  { 'insert-before': <first>Rosa</first> }
)
```

The specification expects:

```text
<name><first>Rosa</first><last>Parks</last></name>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(
  document { <page><page/></page> },
  fn { .//page },
  { 'rename': #section }
)
```

The specification expects:

```text
<section><section/></section>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(
  <a b="1"/>,
  fn { ./@b },
  { 'rename': QName('urn:x', 'x:b') }
)
```

The specification expects:

```text
<a xmlns:x="urn:x" x:b="1"/>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(
  <p:a xmlns:p="u1"><p:b/></p:a>,
  fn { ./*:b },
  { 'rename': QName('u2', 'p:b') }
)
```

The specification expects:

```text
<p:a xmlns:p="u1"><p:b xmlns:p="u2"/></p:a>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(
  <book><author/></book>,
  fn { ./author },
  { 'replace': document { <first/>, <last/> } }
)
```

The specification expects:

```text
<book><first/><last/></book>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(
  <doc xmlns:p="u"><page><p:name/></page></doc>/page,
  fn { .//*:name },
  { 'replace-value': 'Ida Wells' }
)
```

The specification expects:

```text
<page xmlns:p="u"><p:name>Ida Wells</p:name></page>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(<a><b/></a>, fn { .//b }, { 'replace': <b/> })
```

The specification expects:

```text
<a><b/></a>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

```xquery
update(
  <book><draft/><note/></book>,
  fn { ./(draft | note) },
  { 'replace': fn { if (self::draft) { <final/> } } }
)
```

The specification expects:

```text
<book><final/></book>
```

sxml gives:

```text
example.xq:4:1: err:XPST0017: no function with this name and arity is known
```

:::

## See also

[map:remove](/reference/map/remove), [map:put](/reference/map/put), [array:put](/reference/array/put), [fn:jtree](/reference/fn/jtree)
