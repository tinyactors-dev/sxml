---
title: fn:resolve-QName
outline: [2, 3]
---

# fn:resolve-QName

<span class="ref-badge ref-complete">Complete</span>

Turns a `prefix:local` string into an `xs:QName` by looking the prefix up in the namespaces in scope on a given element.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions to create a QName](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-resolve-QName)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:resolve-QName($value as xs:string?, $element as element()) as xs:QName?
```

## When to use it

Use it for names stored as content, a "QName in content", such as an `xsi:type` or `type="ex:Order"` attribute: the prefix means what the document declared, not what the query declared. For names whose prefixes belong to the query, use `parse-QName`.

## Examples

### A type name in an attribute

With this document as the context item:

```xml
<doc xmlns:ex="http://example.com/ns"><field type="ex:Order"/></doc>
```

```xquery
resolve-QName(string(//field/@type), //field) => expanded-QName()
```

sxml prints:

```text
"Q{http://example.com/ns}Order"
```

### An unprefixed name takes the default namespace

With this document as the context item:

```xml
<doc xmlns="http://example.com/default"><field/></doc>
```

```xquery
resolve-QName("Plain", /*:doc/*:field) => expanded-QName()
```

sxml prints:

```text
"Q{http://example.com/default}Plain"
```

### A prefix the element does not know

```xquery
resolve-QName("nope:x", <a/>)
```

raises `err:FONS0004`.

## Notes

- Unlike `parse-QName`, an unprefixed name gets the element's default namespace if it has one. When it should stay in no namespace, use `QName("", $value)` for names without a colon.

## Conformance

- **W3C QT4 test suite** (`fn-resolve-QName`): 27 passed, 0 failed, 0 errors, 4 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:parse-QName](/reference/fn/parse-QName), [fn:QName](/reference/fn/QName), [fn:in-scope-namespaces](/reference/fn/in-scope-namespaces), [fn:namespace-uri-for-prefix](/reference/fn/namespace-uri-for-prefix)
