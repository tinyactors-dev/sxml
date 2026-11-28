---
title: fn:element-with-id
outline: [2, 3]
---

# fn:element-with-id

<span class="ref-badge ref-complete">Complete</span>

Finds the elements of a document identified by the given IDs, like `id`, except where a schema types a child element as `xs:ID`: then it returns the element that child identifies, its parent.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Identifying nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-element-with-id)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:element-with-id($values as xs:string*, $node as xnode() := .) as element()*
```

## When to use it

For IDs held in attributes (`xml:id`, DTD-declared `ID` attributes) it returns exactly what `id` returns. Prefer it in schema-aware code where an ID is an element, such as `<item><code>a1</code>...</item>` with `code` of type `xs:ID`: `element-with-id("a1")` is the `item`, `id("a1")` the `code`.

## Examples

### With attribute IDs it is id

```xquery
let $doc := parse-xml('<doc><item xml:id="a1">A</item><item xml:id="b2">B</item></doc>')
return element-with-id(("b2", "a1"), $doc) ! string()
```

sxml prints:

```text
"A"
"B"
```

### The tree must have a document node

```xquery
element-with-id("a1", <doc><item xml:id="a1"/></doc>)
```

raises `err:FODC0001`.

## Notes

- An element is typed `xs:ID` only by schema validation (`import schema` and `validate` in XQuery), so in untyped documents the two functions never differ.

## Conformance

- **W3C QT4 test suite** (`fn-element-with-id`): 5 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

## See also

[fn:id](/reference/fn/id), [fn:idref](/reference/fn/idref)
