---
title: fn:void
outline: [2, 3]
---

# fn:void

<span class="ref-badge ref-complete">Complete</span>

Ignores its argument and returns the empty sequence.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, General functions on sequences](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-void)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:void($input as item()* := ()) as empty-sequence()
```

## When to use it

Use it where an expression must produce nothing although its operand has a value, for example to discard the result of a call made for its side effect, such as a `file:write`, inside a larger expression.

## Examples

```xquery
void((1, 2, 3))
```

sxml prints:

```text

```

### Called with no argument

```xquery
count(void())
```

sxml prints:

```text
0
```

### Keeping only the side effect of a call

```xquery
void(file:write-text("note.txt", "paid")), file:read-text("note.txt")
```

sxml prints:

```text
"paid"
```

## Notes

- Whether the argument is evaluated is up to the processor. sxml evaluates it, so `void(error())` raises `FOER0000`; another processor may skip it, so code that needs the side effect or the error should not count on either.

## Conformance

- **W3C QT4 test suite** (`fn-void`): 5 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 0 failed, 0 not run here

## See also

[fn:identity](/reference/fn/identity), [fn:empty](/reference/fn/empty)
