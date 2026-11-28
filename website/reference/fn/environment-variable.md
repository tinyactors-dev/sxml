---
title: fn:environment-variable
outline: [2, 3]
---

# fn:environment-variable

<span class="ref-badge ref-complete">Complete</span>

Returns the value of an environment variable of the evaluation, or the empty sequence when there is no variable of that name.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing external information](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-environment-variable)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:environment-variable($name as xs:string) as xs:string?
```

## When to use it

Which variables a query sees is up to the application that runs it. sxml never reads the operating system's environment: the `sxml` command passes none, so the result is always the empty sequence there, and a C program lists the variables it chooses to expose in its dynamic context configuration. Pass settings to a query as external variables instead; they are explicit and typed.

## Examples

### An absent variable

```xquery
environment-variable("ORDERS_DIRECTORY")
```

sxml prints:

```text

```

### A default for an absent variable

```xquery
(environment-variable("ORDERS_DIRECTORY"), "orders")[1]
```

sxml prints:

```text
"orders"
```

## Notes

- Even `HOME` or `PATH` give the empty sequence from the `sxml` command: this keeps queries from reading secrets out of the environment.

## Conformance

- **W3C QT4 test suite** (`fn-environment-variable`): 12 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:available-environment-variables](/reference/fn/available-environment-variables), [fn:system-properties](/reference/fn/system-properties)
