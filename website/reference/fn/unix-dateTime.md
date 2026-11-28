---
title: fn:unix-dateTime
outline: [2, 3]
---

# fn:unix-dateTime

<span class="ref-badge ref-partial">Partial</span>

Converts a Unix timestamp in milliseconds to an `xs:dateTimeStamp` in UTC; with no argument it returns the epoch, 1970-01-01T00:00:00Z.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Constructing a dateTime](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-unix-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:unix-dateTime($value as xs:integer? := 0) as xs:dateTimeStamp
```

## When to use it

Use it for timestamps from JSON APIs, logs and JavaScript's `Date.now()`, which count milliseconds. A timestamp in seconds must be multiplied by 1000 first.

## Examples

### Milliseconds since the epoch

```xquery
unix-dateTime(1795858200000)
```

sxml prints:

```text
xs:dateTimeStamp("2026-11-28T09:30:00Z")
```

### Fractions of a second are kept

```xquery
unix-dateTime(1500)
```

sxml prints:

```text
xs:dateTimeStamp("1970-01-01T00:00:01.5Z")
```

### The other way: a dateTime to Unix milliseconds

```xquery
(xs:dateTime("2026-11-28T09:30:00Z") - unix-dateTime()) div seconds(0.001)
```

sxml prints:

```text
1795858200000
```

## Where sxml differs from the specification

The specification declares `$value as xs:integer?` and makes a negative value an instant before 1970 (`unix-dateTime(-1000)` is 1969-12-31T23:59:59Z). sxml declares `xs:nonNegativeInteger?`, so a negative value raises a type error.

```xquery
unix-dateTime(-1000)
```

sxml today raises `err:XPTY0004`.

## Notes

- The empty sequence counts as 0 and gives the epoch, not the empty sequence.

## Conformance

- **W3C QT4 test suite** (`fn-unix-dateTime`): 22 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 3 passed, 1 failed, 0 not run here
- **Declared type:** parameter $value: the specification declares xs:integer?, sxml xs:nonNegativeInteger?

::: details The specification's examples that fail
```xquery
unix-dateTime(-1000 * 60 * 60 * 24)
```

The specification expects:

```text
xs:dateTime('1969-12-31T00:00:00Z')
```

sxml gives:

```text
ERROR http://www.w3.org/2005/xqt-errors XPTY0004 The value does not match the required type (XPath 4.0, section 3.4, coercion rules)
```

:::

## See also

[fn:build-dateTime](/reference/fn/build-dateTime), [fn:dateTime](/reference/fn/dateTime), [fn:seconds](/reference/fn/seconds)
