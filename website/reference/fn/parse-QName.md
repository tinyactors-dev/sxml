---
title: fn:parse-QName
outline: [2, 3]
---

# fn:parse-QName

<span class="ref-badge ref-complete">Complete</span>

Turns the text of a name, `item`, `prefix:item` or `Q{uri}item`, into an `xs:QName`, resolving a prefix against the namespaces declared in the query.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions to create a QName](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-QName)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-QName($value as xs:string?) as xs:QName?
```

## When to use it

Use it for names that arrive as strings, such as a function or element name in a configuration value. Write them as `Q{uri}local` to be independent of prefix declarations; the result is then the same as `QName(uri, local)`.

## Examples

### The three forms

```xquery
("Q{http://example.com/ns}item", "xs:integer", "item") ! expanded-QName(parse-QName(.))
```

sxml prints:

```text
"Q{http://example.com/ns}item"
"Q{http://www.w3.org/2001/XMLSchema}integer"
"Q{}item"
```

### A prefix inside a URI-qualified name is kept

```xquery
prefix-from-QName(parse-QName("Q{http://example.com/ns}ex:item"))
```

sxml prints:

```text
"ex"
```

### An undeclared prefix

```xquery
parse-QName("nope:item")
```

raises `err:FONS0004`.

### Not a name

```xquery
parse-QName("1st")
```

raises `err:FOCA0002`.

## Notes

- An unprefixed name is in no namespace, whatever the default element namespace. Surrounding whitespace is ignored, and `()` gives `()`.

## Conformance

- **W3C QT4 test suite** (`fn-parse-QName`): 19 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:QName](/reference/fn/QName), [fn:resolve-QName](/reference/fn/resolve-QName), [fn:expanded-QName](/reference/fn/expanded-QName)
