---
title: fn:boolean
outline: [2, 3]
---

# fn:boolean

<span class="ref-badge ref-complete">Complete</span>

Returns the effective boolean value of a sequence: false for the empty sequence, a zero or NaN number, an empty string and `false()`; true for any sequence that starts with a node, and for every other single string, number or boolean.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on Boolean values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-boolean)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:boolean($input as item()*) as xs:boolean
```

## When to use it

Conditions (`if`, predicates, `where`, `and`, `or`) apply this rule themselves, so call `boolean()` only to turn the rule into a value you keep, such as an attribute or a map entry. To read the text `"false"` or `"0"` as false, cast with `xs:boolean` instead.

## Examples

### What counts as false

```xquery
boolean(()), boolean(0), boolean(""), boolean(xs:double("NaN"))
```

sxml prints:

```text
false()
false()
false()
false()
```

### Any non-empty string is true

```xquery
boolean("0"), boolean("false"), xs:boolean("false")
```

sxml prints:

```text
true()
true()
false()
```

### A sequence that starts with a node is true

With this document as the context item:

```xml
<order><item/><item/></order>
```

```xquery
boolean(//item), boolean(//missing)
```

sxml prints:

```text
true()
false()
```

### Two atomic values have no effective boolean value

```xquery
boolean((1, 2))
```

raises `err:FORG0006`.

## Notes

- Maps, arrays, functions, dates and sequences of more than one atomic value raise `FORG0006`: `boolean([])` is an error, not false. Test an array with `array:empty` or `array:size`.

## Conformance

- **W3C QT4 test suite** (`fn-boolean`): 147 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 11 passed, 0 failed, 0 not run here

## See also

[fn:not](/reference/fn/not), [fn:true](/reference/fn/true), [fn:false](/reference/fn/false), [fn:exists](/reference/fn/exists), [fn:empty](/reference/fn/empty)
