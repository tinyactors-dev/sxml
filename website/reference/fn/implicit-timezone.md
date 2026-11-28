---
title: fn:implicit-timezone
outline: [2, 3]
---

# fn:implicit-timezone

<span class="ref-badge ref-complete">Complete</span>

Returns the implicit timezone of the evaluation as an `xs:dayTimeDuration`: the offset that dates and times without a timezone are taken to have when they are compared or converted.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing the context](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-implicit-timezone)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:implicit-timezone() as xs:dayTimeDuration
```

## When to use it

Values without a timezone are compared as if they had this one, so the result of comparing a local time with a UTC time depends on it. The host sets it through the clock; the default is UTC.

## Examples

```xquery
implicit-timezone() instance of xs:dayTimeDuration
```

sxml prints:

```text
true()
```

### The current time is given in it

```xquery
timezone-from-dateTime(current-dateTime()) eq implicit-timezone()
```

sxml prints:

```text
true()
```

## Notes

- sxml's default clock gives `PT0S`, UTC, whatever the operating system's timezone (the `TZ` variable is not read). A program that embeds sxml can give its own clock with another offset.

## Conformance

- **W3C QT4 test suite** (`fn-implicit-timezone`): 27 passed, 0 failed, 0 errors, 0 not run

## See also

[fn:current-dateTime](/reference/fn/current-dateTime), [fn:adjust-dateTime-to-timezone](/reference/fn/adjust-dateTime-to-timezone), [fn:timezone-from-dateTime](/reference/fn/timezone-from-dateTime), [fn:civil-timezone](/reference/fn/civil-timezone)
