---
title: fn:in-scope-prefixes
outline: [2, 3]
---

# fn:in-scope-prefixes

<span class="ref-badge ref-complete">Complete</span>

Returns the prefixes of every namespace binding in force on an element, as strings: `""` stands for the default namespace, and `"xml"` is always among them.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Other properties of nodes](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-in-scope-prefixes)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:in-scope-prefixes($element as element()) as xs:string*
```

## When to use it

It is `map:keys(in-scope-namespaces($element))`. Use `in-scope-namespaces` when you need the URIs too, and `namespace-uri-for-prefix` to look one prefix up.

## Examples

```xquery
sort(in-scope-prefixes(<a xmlns="urn:d" xmlns:z="urn:z"/>))
```

sxml prints:

```text
""
"xml"
"z"
```

### An element with no declarations still has xml

```xquery
in-scope-prefixes(<a/>)
```

sxml prints:

```text
"xml"
```

```xquery
in-scope-prefixes(())
```

raises `err:XPTY0004`.

## Notes

- The order of the prefixes is not defined; sort them when the order matters.

## Conformance

- **W3C QT4 test suite** (`fn-in-scope-prefixes`): 62 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:in-scope-namespaces](/reference/fn/in-scope-namespaces), [fn:namespace-uri-for-prefix](/reference/fn/namespace-uri-for-prefix)
