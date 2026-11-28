---
title: fn:current-date
outline: [2, 3]
---

# fn:current-date

<span class="ref-badge ref-complete">Complete</span>

Returns today's date, in the implicit timezone, as an `xs:date` with that timezone: the date part of `current-dateTime()`.

- **Specification:** [XPath and XQuery Functions and Operators 4.0, Accessing the context](https://qt4cg.org/specifications/xpath-functions-40/Overview.html#func-current-date)
- **Namespace:** `http://www.w3.org/2005/xpath-functions`
- **Available in:** XPath, XQuery, XSLT

## Signature

```xquery
fn:current-date() as xs:date
```

## When to use it

Use it to compare with dates in the data, such as due dates and birthdays; comparing an `xs:date` with `current-dateTime()` would be a type error.

## Examples

```xquery
current-date() instance of xs:date
```

sxml prints:

```text
true()
```

### The date part of the current dateTime

```xquery
current-date() eq xs:date(current-dateTime())
```

sxml prints:

```text
true()
```

### Overdue invoices

With this document as the context item:

```xml
<invoices><invoice due="2001-01-31"/><invoice due="2999-12-31"/></invoices>
```

```xquery
count(//invoice[xs:date(@due) lt current-date()])
```

sxml prints:

```text
1
```

## Notes

- "Today" is the day in the implicit timezone, which is UTC by default in sxml: near midnight it can differ from the local calendar day.

## Conformance

- **W3C QT4 test suite** (`fn-current-date`): 26 passed, 0 failed, 0 errors, 0 not run
- **The specification's examples:** 0 passed, 0 failed, 1 not run here

## See also

[fn:current-dateTime](/reference/fn/current-dateTime), [fn:current-time](/reference/fn/current-time), [fn:format-date](/reference/fn/format-date)
