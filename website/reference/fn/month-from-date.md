---
title: fn:month-from-date
outline: [2, 3]
---

# fn:month-from-date

<span class="ref-badge ref-complete">Complete</span>

Returns the month of an `xs:date` as an integer from 1 to 12.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Extracting components of dates and times](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-month-from-date)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:month-from-date($value as xs:date?) as xs:integer?
```

## Examples

```xquery
month-from-date(xs:date("2026-02-01"))
```

sxml prints:

```text
2
```

### Picking the invoices of one quarter

With this document as the context item:

```xml
<invoices><invoice date="2026-01-31"/><invoice date="2026-04-02"/><invoice date="2026-03-15"/></invoices>
```

```xquery
//invoice[month-from-date(xs:date(@date)) = 1 to 3]/@date ! string()
```

sxml prints:

```text
"2026-01-31"
"2026-03-15"
```

### A string must be cast first

```xquery
month-from-date("2026-02-01")
```

raises `err:XPTY0004`.

## Notes

- It accepts only an `xs:date`; `month-from-dateTime` accepts every date and time type in 4.0.

## Conformance

- **W3C QT4 test suite** (`fn-month-from-date`): 27 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 2 passed, 0 failed, 0 not run here

## See also

[fn:year-from-date](/reference/fn/year-from-date), [fn:day-from-date](/reference/fn/day-from-date), [fn:month-from-dateTime](/reference/fn/month-from-dateTime), [fn:days-in-month](/reference/fn/days-in-month)
