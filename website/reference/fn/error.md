---
title: fn:error
outline: [2, 3]
---

# fn:error

<span class="ref-badge ref-complete">Complete</span>

Raises a dynamic error on purpose, with an error code (a QName), a description, and any value you want to hand to whoever catches it. It never returns.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Raising errors](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-error)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:error(
  $code as xs:QName? := (),
  $description as xs:string? := (),
  $value as item()* := ()
) as xs:error
```

## When to use it

Use it to reject bad input with an error your own code or the caller can recognise: give it a QName in a namespace you own, and catch it with `try { ... } catch prefix:name { ... }`, where `$err:description` and `$err:value` hold what you passed. Without a code it raises `FOER0000`.

## Examples

### Raise and catch an application error

```xquery
declare namespace ord = "urn:orders";
try {
  error(QName("urn:orders", "ord:empty"), "the order has no items", 7)
} catch ord:empty {
  $err:description, $err:value
}
```

sxml prints:

```text
"the order has no items"
7
```

### The default code

```xquery
try { error() } catch * { $err:code }
```

sxml prints:

```text
#Q{http://www.w3.org/2005/xqt-errors}FOER0000
```

### Uncaught, the call fails with the code given

```xquery
error(xs:QName("err:FOAR0001"))
```

raises `err:FOAR0001`.

## Notes

- Its type is `xs:error`, which matches nothing, so `error()` can stand in any expression: `if ($qty ge 0) then $qty else error(...)` keeps the type of `$qty`.
- The prefix in the QName you pass and the one in the `catch` clause need not be the same; the namespace URI and local name are what match.

## Conformance

- **W3C QT4 test suite** (`fn-error`): 103 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:trace](/reference/fn/trace), [fn:message](/reference/fn/message)
