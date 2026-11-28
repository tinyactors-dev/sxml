---
title: fn:expanded-QName
outline: [2, 3]
---

# fn:expanded-QName

<span class="ref-badge ref-complete">Complete</span>

Writes an `xs:QName` as `Q{uri}local`, the text form that names it without depending on any prefix.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions and operators on QNames](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-expanded-QName)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:expanded-QName($value as xs:QName?) as xs:string?
```

## When to use it

Use it to print, log or use as a map key a name whose prefix is irrelevant or unknown: two names with the same expanded form are the same name. `parse-QName` reads the form back.

## Examples

### In a namespace and in none

```xquery
expanded-QName(QName("http://example.com/ns", "ex:item")), expanded-QName(QName("", "item"))
```

sxml prints:

```text
"Q{http://example.com/ns}item"
"Q{}item"
```

### Counting elements by name, ignoring prefixes

With this document as the context item:

```xml
<root xmlns:a="http://example.com/ns" xmlns:b="http://example.com/ns"><a:x/><b:x/><x/></root>
```

```xquery
distinct-values(/root/* ! expanded-QName(node-name()))
```

sxml prints:

```text
"Q{http://example.com/ns}x"
"Q{}x"
```

## Notes

- The URI is not escaped: a namespace URI containing `{` or `}` gives a string that `parse-QName` cannot read back.

## Conformance

- **W3C QT4 test suite** (`fn-expanded-QName`): 8 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:parse-QName](/reference/fn/parse-QName), [fn:QName](/reference/fn/QName), [fn:node-name](/reference/fn/node-name), [fn:namespace-uri-from-QName](/reference/fn/namespace-uri-from-QName)
