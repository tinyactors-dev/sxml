---
title: fn:reverse
outline: [2, 3]
---

# fn:reverse

<span class="ref-badge ref-complete">Complete</span>

Returns the items of a sequence in reverse order.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-reverse)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:reverse($input as item()*) as item()*
```

## When to use it

Use it for "newest first" or for walking ancestors from the nearest one up: `ancestor::*` comes in document order, outermost first, so `reverse(ancestor::*)` gives the parent first.

## Examples

```xquery
reverse(("a", "b", "c"))
```

sxml prints:

```text
"c"
"b"
"a"
```

### Nodes, newest first

With this document as the context item:

```xml
<log><entry n="1"/><entry n="2"/><entry n="3"/></log>
```

```xquery
reverse(/log/entry) ! string(@n)
```

sxml prints:

```text
"3"
"2"
"1"
```

### An array is one item

```xquery
reverse([1, 2, 3]), array:reverse([1, 2, 3])
```

sxml prints:

```text
[1,2,3]
[3,2,1]
```

## Notes

- To reverse the members of an array, use `array:reverse`; to reverse a string, `string-join(reverse(characters($s)))`.

## Conformance

- **W3C QT4 test suite** (`fn-reverse`): 70 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[array:reverse](/reference/array/reverse), [fn:sort](/reference/fn/sort), [fn:slice](/reference/fn/slice)
