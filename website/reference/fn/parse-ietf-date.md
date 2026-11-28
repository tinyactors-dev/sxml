---
title: fn:parse-ietf-date
outline: [2, 3]
---

# fn:parse-ietf-date

<span class="ref-badge ref-complete">Complete</span>

Reads a date in the formats of HTTP and e-mail headers, such as `"Sat, 28 Nov 2026 09:30:00 GMT"`, and returns it as an `xs:dateTime` with a timezone.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Parsing dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-parse-ietf-date)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:parse-ietf-date($value as xs:string?) as xs:dateTime?
```

## When to use it

Use it for `Date`, `Last-Modified` and `Expires` headers, RSS `pubDate` elements and mail headers. For ISO 8601 text such as `"2026-11-28T09:30:00Z"` cast with `xs:dateTime()` instead: this function refuses it.

## Examples

### An HTTP date

```xquery
parse-ietf-date("Sat, 28 Nov 2026 09:30:00 GMT")
```

sxml prints:

```text
xs:dateTime("2026-11-28T09:30:00Z")
```

### Offsets and zone names

```xquery
parse-ietf-date("28 Nov 2026 09:30 +0100"),
parse-ietf-date("Sat, 28 Nov 2026 09:30:00 EST")
```

sxml prints:

```text
xs:dateTime("2026-11-28T09:30:00+01:00")
xs:dateTime("2026-11-28T09:30:00-05:00")
```

### The asctime form

```xquery
parse-ietf-date("Sat Nov 28 09:30:00 2026")
```

sxml prints:

```text
xs:dateTime("2026-11-28T09:30:00Z")
```

### ISO 8601 is not an IETF date

```xquery
parse-ietf-date("2026-11-28T09:30:00Z")
```

raises `err:FORG0010`.

## Notes

- A two-digit year has 1900 added: `"28-Nov-26"` is 1926, not 2026. The day name is ignored, even when it is the wrong day.
- Without a timezone the result is in UTC. Names of months, days and zones are matched without regard to case.

## Conformance

- **W3C QT4 test suite** (`fn-parse-ietf-date`): 105 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 5 passed, 0 failed, 0 not run here

## See also

[fn:format-dateTime](/reference/fn/format-dateTime), [fn:dateTime](/reference/fn/dateTime), [fn:unix-dateTime](/reference/fn/unix-dateTime)
