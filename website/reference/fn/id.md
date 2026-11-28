---
title: fn:id
outline: [2, 3]
---

# fn:id

<span class="ref-badge ref-complete">Complete</span>

Finds the elements of a document whose ID matches one of the given strings, each of which may hold several whitespace-separated IDs. The result is in document order, without duplicates.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Identifying nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-id)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:id($values as xs:string*, $node as xnode() := .) as element()*
```

## When to use it

Use it to follow ID references, such as `id(@ref)` for an `IDREF` attribute. An ID is an `xml:id` attribute, an attribute declared `ID` in the DTD, or a value a schema types as `xs:ID`; an attribute merely called `id` is not one. For a plain attribute, use a predicate (`//*[@id = $ref]`) or a key in XSLT.

## Examples

### xml:id attributes, several IDs in one string

```xquery
let $doc := parse-xml('<doc><item xml:id="a1">A</item><item xml:id="b2">B</item></doc>')
return id("b2 a1 missing", $doc) ! string()
```

sxml prints:

```text
"A"
"B"
```

### An attribute declared ID in the DTD

```xquery
let $doc := parse-xml('<!DOCTYPE doc [<!ATTLIST item code ID #IMPLIED>]><doc><item code="a1">A</item></doc>')
return id("a1", $doc) ! string()
```

sxml prints:

```text
"A"
```

### An attribute named id is not an ID

```xquery
id("a1", parse-xml('<doc><item id="a1"/></doc>'))
```

sxml prints:

```text

```

### The tree must have a document node

```xquery
id("a1", <doc><item xml:id="a1"/></doc>)
```

raises `err:FODC0001`.

## Notes

- When a schema types an element itself as `xs:ID` (as in `<code>a1</code>`), `id` returns that element, not the one it identifies; `element-with-id` returns its parent.

## Conformance

- **W3C QT4 test suite** (`fn-id`): 61 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

## See also

[fn:element-with-id](/reference/fn/element-with-id), [fn:idref](/reference/fn/idref), [fn:key](/reference/fn/key), [fn:generate-id](/reference/fn/generate-id)
