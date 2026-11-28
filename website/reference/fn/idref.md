---
title: fn:idref
outline: [2, 3]
---

# fn:idref

<span class="ref-badge ref-complete">Complete</span>

Finds the attributes and elements of a document that refer to the given IDs: those typed `IDREF` or `IDREFS` (by the DTD or a schema) whose value contains one of them. It is `id` in the opposite direction.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Identifying nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-idref)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:idref($values as xs:string*, $node as xnode() := .) as xnode()*
```

## When to use it

Use it to answer "who points at this?", such as the items that reference a given product. The result is the referring attribute or element; step to its parent (`idref($id)/..`) for the element that carries an attribute reference.

## Examples

### The referring attributes and their elements

```xquery
let $doc := parse-xml('<!DOCTYPE doc [<!ATTLIST item code ID #IMPLIED refs IDREFS #IMPLIED>]>
<doc><item code="a1"/><item code="b2" refs="a1 c3"/><item code="c3" refs="a1"/></doc>')
return idref("a1", $doc) ! ../@code ! string()
```

sxml prints:

```text
"b2"
"c3"
```

### Untyped attributes are not references

```xquery
idref("a1", parse-xml('<doc><item ref="a1"/></doc>'))
```

sxml prints:

```text

```

### The tree must have a document node

```xquery
idref("a1", <doc/>)
```

raises `err:FODC0001`.

## Notes

- Unlike `id`, each string is one ID: `idref("a1 b2")` looks for nothing, since `a1 b2` is not a valid ID.

## Conformance

- **W3C QT4 test suite** (`fn-idref`): 54 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

## See also

[fn:id](/reference/fn/id), [fn:element-with-id](/reference/fn/element-with-id)
