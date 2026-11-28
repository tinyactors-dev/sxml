---
title: fn:generate-id
outline: [2, 3]
---

# fn:generate-id

<span class="ref-badge ref-complete">Complete</span>

Returns a short string that identifies a node: the same node always gives the same string within one run, different nodes give different strings, and the string is a valid XML name.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Identifying nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-generate-id)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:generate-id($node as node()? := .) as xs:string
```

## When to use it

Use it to make anchors and links in generated HTML (`id="{generate-id($section)}"` and `href="#{generate-id($section)}"`), or as a map key standing for a node. To test whether two nodes are the same, `$a is $b` is simpler.

## Examples

### Same node, same ID; different nodes, different IDs

```xquery
let $doc := parse-xml("<a><b/><b/></a>")
return (generate-id($doc//b[1]) eq generate-id(($doc//b)[1]),
        generate-id($doc//b[1]) eq generate-id($doc//b[2]))
```

sxml prints:

```text
true()
false()
```

### Always an XML name

```xquery
parse-xml("<a><b/><b/></a>")//b ! generate-id() ! (. castable as xs:NCName)
```

sxml prints:

```text
true()
true()
```

### The empty sequence gives ""

```xquery
generate-id(())
```

sxml prints:

```text
""
```

## Notes

- The strings are not stable: do not store them or compare them across runs. Nor are they guaranteed to differ from IDs already in the document.

## Conformance

- **W3C QT4 test suite** (`fn-generate-id`): 38 passed, 0 failed, 0 errors, 3 not run

## See also

[fn:id](/reference/fn/id), [fn:path](/reference/fn/path)
