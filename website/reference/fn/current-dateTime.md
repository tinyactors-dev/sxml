---
title: fn:current-dateTime
outline: [2, 3]
---

# fn:current-dateTime

<span class="ref-badge ref-complete">Complete</span>

Returns the moment the evaluation started, as an `xs:dateTimeStamp` in the implicit timezone. Every call within one query or transformation returns the same value.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing the context](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-current-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:current-dateTime() as xs:dateTimeStamp
```

## When to use it

Use it for timestamps in generated output and for comparing dates in the data with now, such as `//subscription[xs:dateTime(@ends) lt current-dateTime()]`. It does not advance while the query runs, so it cannot time an expression.

## Examples

### The same value everywhere in one evaluation

```xquery
current-dateTime() eq current-dateTime()
```

sxml prints:

```text
true()
```

### It always has a timezone

```xquery
current-dateTime() instance of xs:dateTimeStamp,
timezone-from-dateTime(current-dateTime()) eq implicit-timezone()
```

sxml prints:

```text
true()
true()
```

### Days until a deadline

```xquery
days-from-duration(xs:date("2099-01-01") - current-date()) gt 0
```

sxml prints:

```text
true()
```

## Notes

- The value comes from the clock the host gives sxml. The default clock is the system's UTC clock, and the implicit timezone is UTC, so the `sxml` program prints a time ending in `Z`.

## Conformance

- **W3C QT4 test suite** (`fn-current-dateTime`): 27 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[fn:current-date](/reference/fn/current-date), [fn:current-time](/reference/fn/current-time), [fn:implicit-timezone](/reference/fn/implicit-timezone), [fn:format-dateTime](/reference/fn/format-dateTime)
