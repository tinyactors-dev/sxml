---
title: fn:current-time
outline: [2, 3]
---

# fn:current-time

<span class="ref-badge ref-complete">Complete</span>

Returns the time of day at which the evaluation started, in the implicit timezone, as an `xs:time`: the time part of `current-dateTime()`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing the context](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-current-time)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:current-time() as xs:time
```

## Examples

```xquery
current-time() instance of xs:time
```

sxml prints:

```text
true()
```

### The time part of the current dateTime

```xquery
current-time() eq xs:time(current-dateTime())
```

sxml prints:

```text
true()
```

### Formatted for a page footer

```xquery
matches(format-time(current-time(), "[H01]:[m01]"), "^\d\d:\d\d$")
```

sxml prints:

```text
true()
```

## Notes

- Like `current-dateTime`, it is fixed for the whole evaluation; two calls never differ.

## Conformance

- **W3C QT4 test suite** (`fn-current-time`): 24 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[fn:current-dateTime](/reference/fn/current-dateTime), [fn:current-date](/reference/fn/current-date), [fn:format-time](/reference/fn/format-time)
