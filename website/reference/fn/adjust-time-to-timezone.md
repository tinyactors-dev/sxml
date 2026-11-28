---
title: fn:adjust-time-to-timezone
outline: [2, 3]
---

# fn:adjust-time-to-timezone

<span class="ref-badge ref-complete">Complete</span>

Gives an `xs:time` another timezone: a time with a timezone is converted to the same moment's clock time there, wrapping around midnight; a time without one gets the timezone attached.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Adjusting timezones on dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-adjust-time-to-timezone)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:adjust-time-to-timezone(
  $value as xs:time?,
  $timezone as xs:dayTimeDuration? := fn:implicit-timezone()
) as xs:time?
```

## Examples

### A call at 09:30 in New York is 23:30 in Tokyo

```xquery
adjust-time-to-timezone(xs:time("09:30:00-05:00"), xs:dayTimeDuration("PT9H"))
```

sxml prints:

```text
xs:time("23:30:00+09:00")
```

### A local time gets the timezone attached

```xquery
adjust-time-to-timezone(xs:time("09:30:00"), xs:dayTimeDuration("PT9H"))
```

sxml prints:

```text
xs:time("09:30:00+09:00")
```

### Removing the timezone

```xquery
adjust-time-to-timezone(xs:time("09:30:00+09:00"), ())
```

sxml prints:

```text
xs:time("09:30:00")
```

## Notes

- A time has no date, so the change of day is lost: use `adjust-dateTime-to-timezone` when the day matters.
- With one argument it uses the implicit timezone of the environment.

## Conformance

- **W3C QT4 test suite** (`fn-adjust-time-to-timezone`): 42 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 6 passed, 0 failed, 1 not run here

## See also

[fn:adjust-dateTime-to-timezone](/reference/fn/adjust-dateTime-to-timezone), [fn:adjust-date-to-timezone](/reference/fn/adjust-date-to-timezone), [fn:timezone-from-time](/reference/fn/timezone-from-time)
