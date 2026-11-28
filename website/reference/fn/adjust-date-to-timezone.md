---
title: fn:adjust-date-to-timezone
outline: [2, 3]
---

# fn:adjust-date-to-timezone

<span class="ref-badge ref-complete">Complete</span>

Gives an `xs:date` another timezone. A date with a timezone is read as its first instant, midnight, and moved, so the day can change; a date without one simply gets the timezone attached.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Adjusting timezones on dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-adjust-date-to-timezone)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:adjust-date-to-timezone(
  $value as xs:date?,
  $timezone as xs:dayTimeDuration? := fn:implicit-timezone()
) as xs:date?
```

## Examples

### Midnight in Paris is the evening before in New York

```xquery
adjust-date-to-timezone(xs:date("2026-11-28+01:00"), xs:dayTimeDuration("-PT5H"))
```

sxml prints:

```text
xs:date("2026-11-27-05:00")
```

### A date without a timezone keeps its day

```xquery
adjust-date-to-timezone(xs:date("2026-11-28"), xs:dayTimeDuration("-PT5H"))
```

sxml prints:

```text
xs:date("2026-11-28-05:00")
```

### Removing the timezone

```xquery
adjust-date-to-timezone(xs:date("2026-11-28+01:00"), ())
```

sxml prints:

```text
xs:date("2026-11-28")
```

## Notes

- The day shifts only towards the west: moving midnight to a timezone further east keeps the same day, a later hour of it.
- With one argument it uses the implicit timezone of the environment; pass the timezone explicitly for a reproducible result.

## Conformance

- **W3C QT4 test suite** (`fn-adjust-date-to-timezone`): 41 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 4 passed, 0 failed, 2 not run here

## See also

[fn:adjust-dateTime-to-timezone](/reference/fn/adjust-dateTime-to-timezone), [fn:adjust-time-to-timezone](/reference/fn/adjust-time-to-timezone), [fn:timezone-from-date](/reference/fn/timezone-from-date)
