---
title: fn:is-NaN
outline: [2, 3]
---

# fn:is-NaN

<span class="ref-badge ref-complete">Complete</span>

Tests whether a value is the floating-point NaN ("not a number"), the value `number()` returns for text that is not a number.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Testing for NaN](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-is-NaN)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:is-NaN($value as xs:anyAtomicType) as xs:boolean
```

## When to use it

Use it after `number()` to find input that did not convert. A comparison cannot do this: NaN is not equal to anything, itself included, so `$x = xs:double("NaN")` is always false.

## Examples

### Finding values that are not numbers

With this document as the context item:

```xml
<prices><price>12.50</price><price>n/a</price></prices>
```

```xquery
//price[is-NaN(number())] ! string()
```

sxml prints:

```text
"n/a"
```

### Only a float or double NaN counts

```xquery
is-NaN(math:sqrt(-1)), is-NaN("NaN"), is-NaN(23)
```

sxml prints:

```text
true()
false()
false()
```

### NaN is not equal to itself

```xquery
xs:double("NaN") = xs:double("NaN")
```

sxml prints:

```text
false()
```

## Notes

- The argument is a single atomic value: `is-NaN(())` raises `XPTY0004` instead of returning false.

## Conformance

- **W3C QT4 test suite** (`fn-is-NaN`): 16 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 0 not run here

## See also

[fn:number](/reference/fn/number), [fn:boolean](/reference/fn/boolean)
