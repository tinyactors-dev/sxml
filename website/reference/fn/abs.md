---
title: fn:abs
outline: [2, 3]
---

# fn:abs

<span class="ref-badge ref-complete">Complete</span>

Returns the absolute value of a number, keeping its numeric type: an `xs:integer` stays an `xs:integer`, a `xs:double` stays a `xs:double`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Functions on numeric values](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-abs)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:abs($value as xs:numeric?) as xs:numeric?
```

## When to use it

Use it where only the size of a difference matters, as in a tolerance check: `abs($actual - $expected) le 0.005`.

## Examples

### The type is kept

```xquery
abs(-42), abs(-3.50), abs(xs:double("-0"))
```

sxml prints:

```text
42
3.5
0.0e0
```

### Untyped input is converted to xs:double

With this document as the context item:

```xml
<balance>-12.5</balance>
```

```xquery
abs(/balance)
```

sxml prints:

```text
1.25e1
```

### A string is not a number

```xquery
abs("-1")
```

raises `err:XPTY0004`.

## Notes

- The empty sequence gives the empty sequence: `abs(())` is `()`, not 0.
- Values read from an untyped document are `xs:untypedAtomic` and become `xs:double`, so `abs(/balance)` prints `1.25e1`; cast first (`abs(xs:decimal(/balance))`) to stay in decimals.

## Conformance

- **W3C QT4 test suite** (`fn-abs`, `prod-ItemTypeDecl`): 272 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:round](/reference/fn/round), [fn:floor](/reference/fn/floor), [fn:ceiling](/reference/fn/ceiling), [fn:round-half-to-even](/reference/fn/round-half-to-even)
