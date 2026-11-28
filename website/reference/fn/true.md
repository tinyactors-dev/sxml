---
title: fn:true
outline: [2, 3]
---

# fn:true

<span class="ref-badge ref-complete">Complete</span>

Returns the boolean value true. XPath has no literal for it, so `true()` is how you write the constant.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Boolean constant functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-true)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:true() as xs:boolean
```

## When to use it

Use it where an expression needs a fixed `xs:boolean`: a default for a parameter, a value in a map, or an option such as `{ "indent": true() }`. To test whether something is true, use the value itself in the condition, not a comparison with `true()`.

## Examples

```xquery
true(), true() instance of xs:boolean
```

sxml prints:

```text
true()
true()
```

### A boolean option for serialization

```xquery
serialize(<a><b/></a>, { "indent": true() }) => contains("
")
```

sxml prints:

```text
true()
```

## Notes

- `"true"` is a string, not a boolean: `"false"` is a non-empty string, so its effective boolean value is true. Write `true()` or `xs:boolean("true")`.

## Conformance

- **W3C QT4 test suite** (`fn-true`): 25 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:false](/reference/fn/false), [fn:boolean](/reference/fn/boolean), [fn:not](/reference/fn/not)
