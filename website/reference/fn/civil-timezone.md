---
title: fn:civil-timezone
outline: [2, 3]
---

# fn:civil-timezone

<span class="ref-badge ref-complete">Complete</span>

Looks up the UTC offset a place uses at a given moment, from the IANA timezone database, so summer time is taken into account. The place is an IANA name such as `"Europe/Berlin"`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Adjusting timezones on dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-civil-timezone)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:civil-timezone($value as xs:dateTime, $place as xs:string? := ()) as xs:dayTimeDuration
```

## When to use it

Timezone offsets in XDM values are fixed numbers. Use this function to find the right number for a named zone on a given date, then pass it to `adjust-dateTime-to-timezone` to get the local time there.

## Examples

### Winter and summer in Berlin

```xquery
civil-timezone(xs:dateTime("2026-01-01T12:00:00Z"), "Europe/Berlin"),
civil-timezone(xs:dateTime("2026-07-01T12:00:00Z"), "Europe/Berlin")
```

sxml prints:

```text
xs:dayTimeDuration("PT1H")
xs:dayTimeDuration("PT2H")
```

### The local time in Kolkata

```xquery
let $t := xs:dateTime("2026-07-01T12:00:00Z")
return adjust-dateTime-to-timezone($t, civil-timezone($t, "Asia/Kolkata"))
```

sxml prints:

```text
xs:dateTime("2026-07-01T17:30:00+05:30")
```

### An unknown place

```xquery
civil-timezone(xs:dateTime("2026-07-01T12:00:00Z"), "Mars/Olympus")
```

raises `err:FODT0004`.

## Notes

- Without a place it uses the default place of the dynamic context, and a `$value` without a timezone is read in the implicit timezone; both depend on the environment, so give them explicitly for a reproducible result.

## Conformance

- **W3C QT4 test suite** (`fn-civil-timezone`): 9 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 4 not run here

## See also

[fn:adjust-dateTime-to-timezone](/reference/fn/adjust-dateTime-to-timezone), [fn:timezone-from-dateTime](/reference/fn/timezone-from-dateTime), [fn:implicit-timezone](/reference/fn/implicit-timezone)
