---
title: fn:false
outline: [2, 3]
---

# fn:false

<span class="ref-badge ref-complete">Complete</span>

Returns the boolean value false. XPath has no literal for it, so `false()` is how you write the constant.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Boolean constant functions](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-false)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:false() as xs:boolean
```

## When to use it

Use it for a fixed `xs:boolean`: a default, a map entry or an option value such as `{ "indent": false() }`. To negate a condition, use `not()`.

## Examples

```xquery
false(), false() instance of xs:boolean
```

sxml prints:

```text
false()
true()
```

### A string is not a boolean

```xquery
boolean("false"), xs:boolean("false") eq false()
```

sxml prints:

```text
true()
true()
```

## Notes

- The string `"false"` has the effective boolean value true, because it is not empty. Cast it with `xs:boolean("false")` to get `false()`.

## Conformance

- **W3C QT4 test suite** (`fn-false`): 25 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 1 passed, 0 failed, 0 not run here

## See also

[fn:true](/reference/fn/true), [fn:boolean](/reference/fn/boolean), [fn:not](/reference/fn/not)
