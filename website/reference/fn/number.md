---
title: fn:number
outline: [2, 3]
---

# fn:number

<span class="ref-badge ref-complete">Complete</span>

Converts a value to an `xs:double`, returning NaN instead of raising an error when it cannot be converted. Without an argument it converts the context value.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Parsing numbers](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-number)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:number($value as xs:anyAtomicType? := .) as xs:double
```

## When to use it

Use it on input you do not trust, then test the result with `is-NaN`. When the value must be a number and anything else is a mistake, cast with `xs:double(...)` or `xs:decimal(...)` instead: a failed cast raises `FORG0001` where `number()` quietly gives NaN.

## Examples

### Strings to doubles

```xquery
number("12"), number(" 1e3 "), number("INF")
```

sxml prints:

```text
1.2e1
1.0e3
INF
```

### What does not convert is NaN, not an error

```xquery
number("twelve"), number("1,5"), number(())
```

sxml prints:

```text
NaN
NaN
NaN
```

### The context value, in a path step

With this document as the context item:

```xml
<order><item price="3.5"/><item price="4"/></order>
```

```xquery
//@price ! number()
```

sxml prints:

```text
3.5e0
4.0e0
```

```xquery
number((1, 2))
```

raises `err:XPTY0004`.

## Notes

- The result is always an `xs:double`, so decimals lose exactness: sum prices with `sum(//@price ! xs:decimal(.))`, not with `number()`.
- `true()` converts to 1 and `false()` to 0; a date or another non-numeric type gives NaN.

## Conformance

- **W3C QT4 test suite** (`fn-number`): 74 passed, 0 failed, 0 errors, 6 not run
- **The specification's examples:** 9 passed, 0 failed, 0 not run here

## See also

[fn:is-NaN](/reference/fn/is-NaN), [fn:parse-integer](/reference/fn/parse-integer), [fn:string](/reference/fn/string), [fn:boolean](/reference/fn/boolean)
