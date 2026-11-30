---
title: XPath guide
outline: [2, 2]
---

<script setup>
import inputXml from './examples/orders.xml?raw'

const query = '/orders/order[xs:integer(@quantity) ge 3]/@id ! string(.)'
</script>

# XPath

Use XPath to select nodes and compute values from an XML document. An XPath expression can return nodes, strings, numbers, or a sequence of results.

## Select orders by quantity

This document has three orders. Each order stores its identifier, quantity, and unit price as attributes.

Start at the document root, select the `order` elements, then keep the ones whose quantity is at least three. `@id` selects the identifier attributes. The simple map operator `!` applies `string(.)` to each selected attribute.

<BookExercise :config="{ engine: 'xpath', program: query, inputXml, method: 'text' }" expanded />

The result contains `B2` and `C3`. Try changing `ge` to `gt`. Only `B2` remains.

## Syntax reference

Browse the [XPath language reference](/reference/xpath-reference/) for operators, precedence, axes, node tests, and expression forms, each with a runnable example.

| Syntax | What it does | Example |
| --- | --- | --- |
| `/`, `//` | Follow a path or look among descendants | `/orders/order`, `//order` |
| `@` | Select an attribute | `order/@id` |
| `[condition]` | Filter nodes from the preceding step | `order[@id = "B2"]` |
| `.` | Refer to the current item | `string(.)` |
| `!` | Evaluate an expression for each item | `order/@quantity ! xs:integer(.)` |
| `count()`, `sum()` | Reduce a sequence to a number | `count(/orders/order)` |

Use `Q{uri}local-name` to match a name in a specific namespace, or `*:local-name` to match that local name in any namespace. The book uses the latter to inspect SpreadsheetML. [Read a payment row](/book/open-the-workbook#read-the-first-payment-row)

## Further reference

- [The sxml function catalog](/reference/#all-functions), including [`fn:count`](/reference/fn/count), [`fn:sum`](/reference/fn/sum), and [`fn:distinct-values`](/reference/fn/distinct-values)
- [XQuery](/reference/xquery) for assembling new trees from selected data
- [XPath 4.0 language draft](https://qt4cg.org/specifications/xquery-40/xpath-40.html)
