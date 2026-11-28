---
title: fn:adjust-dateTime-to-timezone
outline: [2, 3]
---

# fn:adjust-dateTime-to-timezone

<span class="ref-badge ref-complete">Complete</span>

Expresses an `xs:dateTime` in another timezone. A value with a timezone keeps its instant and gets a new local time; a value without one keeps its local time and gets the timezone attached.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Adjusting timezones on dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-adjust-dateTime-to-timezone)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:adjust-dateTime-to-timezone(
  $value as xs:dateTime?,
  $timezone as xs:dayTimeDuration? := fn:implicit-timezone()
) as xs:dateTime?
```

## When to use it

Use it to show a time in a reader's timezone, or to bring values to UTC before reading components such as the day. With `()` as the timezone it removes the timezone and keeps the local time.

## Examples

### The same instant, another local time

```xquery
adjust-dateTime-to-timezone(xs:dateTime("2026-11-28T09:30:00-05:00"), xs:dayTimeDuration("PT1H"))
```

sxml prints:

```text
xs:dateTime("2026-11-28T15:30:00+01:00")
```

### A local time gets a timezone attached

```xquery
adjust-dateTime-to-timezone(xs:dateTime("2026-11-28T09:30:00"), xs:dayTimeDuration("PT1H"))
```

sxml prints:

```text
xs:dateTime("2026-11-28T09:30:00+01:00")
```

### Dropping the timezone

```xquery
adjust-dateTime-to-timezone(xs:dateTime("2026-11-28T09:30:00-05:00"), ())
```

sxml prints:

```text
xs:dateTime("2026-11-28T09:30:00")
```

### Offsets go from -14 to +14 hours, in whole minutes

```xquery
adjust-dateTime-to-timezone(xs:dateTime("2026-11-28T09:30:00Z"), xs:dayTimeDuration("PT15H"))
```

raises `err:FODT0003`.

## Notes

- With one argument it adjusts to the implicit timezone, which depends on the environment sxml runs in; pass the timezone explicitly for a reproducible result.
- For a named zone with summer time, look up the offset first: `adjust-dateTime-to-timezone($t, civil-timezone($t, "Europe/Berlin"))`.

## Conformance

- **W3C QT4 test suite** (`fn-adjust-dateTime-to-timezone`): 50 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 7 passed, 0 failed, 1 not run here

## See also

[fn:adjust-date-to-timezone](/reference/fn/adjust-date-to-timezone), [fn:adjust-time-to-timezone](/reference/fn/adjust-time-to-timezone), [fn:civil-timezone](/reference/fn/civil-timezone), [fn:timezone-from-dateTime](/reference/fn/timezone-from-dateTime)
