---
title: fn:dateTime
outline: [2, 3]
---

# fn:dateTime

<span class="ref-badge ref-complete">Complete</span>

Joins an `xs:date` and an `xs:time` into one `xs:dateTime`, carrying over the timezone that either of them has.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Constructing a dateTime](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-dateTime)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:dateTime($date as xs:date?, $time as xs:time?) as xs:dateTime?
```

## When to use it

Use it when a date and a time arrive separately, for example as two attributes, and you need one instant to compare or to subtract.

## Examples

### A date and a time from two attributes

With this document as the context item:

```xml
<booking date="2026-11-28" time="09:30:00"/>
```

```xquery
dateTime(xs:date(/booking/@date), xs:time(/booking/@time))
```

sxml prints:

```text
xs:dateTime("2026-11-28T09:30:00")
```

### One timezone is enough

```xquery
dateTime(xs:date("2026-11-28+01:00"), xs:time("09:30:00"))
```

sxml prints:

```text
xs:dateTime("2026-11-28T09:30:00+01:00")
```

### Two different timezones are an error

```xquery
dateTime(xs:date("2026-11-28+01:00"), xs:time("09:30:00+02:00"))
```

raises `err:FORG0008`.

## Notes

- If either argument is the empty sequence, the result is the empty sequence.
- `xs:time("24:00:00")` is the same value as `00:00:00`, so it gives midnight at the start of the date, not of the next day.

## Conformance

- **W3C QT4 test suite** (`fn-dateTime`): 52 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:build-dateTime](/reference/fn/build-dateTime), [fn:adjust-dateTime-to-timezone](/reference/fn/adjust-dateTime-to-timezone), [fn:parts-of-dateTime](/reference/fn/parts-of-dateTime)
