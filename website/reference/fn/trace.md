---
title: fn:trace
outline: [2, 3]
---

# fn:trace

<span class="ref-badge ref-complete">Complete</span>

Returns its input unchanged and, as a side effect, writes it to a diagnostic output with an optional label. sxml writes the label, a colon and the value (by the adaptive method) to standard error.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Diagnostic tracing](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-trace)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:trace($input as item()*, $label as xs:string? := ()) as item()*
```

## When to use it

Wrap an expression in it while debugging to see an intermediate value without changing the result; it fits in an arrow chain: `//book[@price > 100] => trace("expensive") => count()`. To log something that is not part of the result, use `message`, which returns nothing.

## Examples

### The value passes through

```xquery
(1, 2) => trace("n") => sum()
```

sxml prints:

```text
3
```

### Nodes pass through too

```xquery
trace(<order id="7"/>, "order")/@id ! string()
```

sxml prints:

```text
"7"
```

## Notes

- sxml adds `: ` after the label itself (the first example writes `n: 1 2`), so a label that ends with a colon shows two.
- What is written, and in what order, may change with the optimizer; trace output is for people, not for programs to parse.

## Conformance

- **W3C QT4 test suite** (`fn-trace`): 31 passed, 0 failed, 0 errors, 1 not run
- **The specification's examples:** 0 passed, 0 failed, 2 not run here

## See also

[fn:message](/reference/fn/message), [fn:error](/reference/fn/error)
