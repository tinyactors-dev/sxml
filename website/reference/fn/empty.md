---
title: fn:empty
outline: [2, 3]
---

# fn:empty

<span class="ref-badge ref-complete">Complete</span>

Tells whether a sequence has no items at all: `true` for `()`, `false` for anything else, even an empty string or an empty array.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-empty)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:empty($input as item()*) as xs:boolean
```

## When to use it

Use it to test whether a path found anything, as in `if (empty(//error)) then ...`. Its opposite is `exists`; prefer either one to `count($x) = 0`, which says the same thing less directly.

## Examples

### Only the empty sequence is empty

```xquery
empty(()), empty(""), empty([]), empty(0)
```

sxml prints:

```text
true()
false()
false()
false()
```

### Did a path select anything?

With this document as the context item:

```xml
<order><item sku="A1"/></order>
```

```xquery
empty(/order/discount), empty(/order/item)
```

sxml prints:

```text
true()
false()
```

## Notes

- An empty string, an empty array and an empty map are each one item, so `empty` is `false` for them. To test for a string with no characters, use `$s = ""` or `not(string($s))`; for an array, `array:size($a) = 0`.

## Conformance

- **W3C QT4 test suite** (`fn-empty`): 54 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:exists](/reference/fn/exists), [fn:count](/reference/fn/count), [fn:boolean](/reference/fn/boolean), [fn:not](/reference/fn/not)
