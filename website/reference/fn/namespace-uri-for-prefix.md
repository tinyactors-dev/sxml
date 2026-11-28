---
title: fn:namespace-uri-for-prefix
outline: [2, 3]
---

# fn:namespace-uri-for-prefix

<span class="ref-badge ref-complete">Complete</span>

Looks a prefix up among the namespaces in scope on an element and returns the URI it is bound to, or the empty sequence when it is unbound. `""` or `()` asks for the default namespace.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-namespace-uri-for-prefix)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:namespace-uri-for-prefix($value as (xs:NCName | enum(''))?, $element as element()) as xs:anyURI?
```

## When to use it

Use it to interpret a prefixed name that appears in content rather than in markup, such as `type="ex:Rush"`: split off the prefix and look it up on the element that carries the value. `resolve-QName` does both steps in one call.

## Examples

```xquery
let $e := <a xmlns="urn:one" xmlns:z="urn:two"/>
return (namespace-uri-for-prefix("z", $e), namespace-uri-for-prefix("", $e))
```

sxml prints:

```text
"urn:two"
"urn:one"
```

### Resolving a QName in an attribute value

```xquery
let $e := <order xmlns:ex="urn:example" type="ex:Rush"/>
return namespace-uri-for-prefix(substring-before($e/@type, ":"), $e)
```

sxml prints:

```text
"urn:example"
```

### An unbound prefix

```xquery
namespace-uri-for-prefix("q", <a/>)
```

sxml prints:

```text

```

### The prefix must be a valid NCName

```xquery
namespace-uri-for-prefix("1a", <a/>)
```

raises `err:XPTY0004`.

## Notes

- The element comes second, and it is required: there is no form that uses the context item.

## Conformance

- **W3C QT4 test suite** (`fn-namespace-uri-for-prefix`): 30 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:in-scope-namespaces](/reference/fn/in-scope-namespaces), [fn:resolve-QName](/reference/fn/resolve-QName), [fn:namespace-uri](/reference/fn/namespace-uri)
