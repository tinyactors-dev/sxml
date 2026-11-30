---
title: XQuery guide
outline: [2, 2]
---

<script setup>
import inputXml from './examples/orders.xml?raw'
import program from './examples/order-summary.xq?raw'
</script>

# XQuery

Use XQuery to select data with XPath, bind variables, and assemble new results. A query can produce XML, JSON, plain text, or other values.

## Build an order summary

Given the same [orders document as the XPath tutorial](/reference/xpath#select-orders-by-quantity), build a new XML element containing one line for each order of at least three units. The `for` clause walks the selected orders, `let` binds values, `where` keeps matching orders, and `return` creates each line. Braces inside an XML constructor evaluate an expression and insert its result.

<<< ./examples/order-summary.xq{xquery}

<BookExercise :config="{ engine: 'xquery', program, inputXml, method: 'xml' }" />

The result has a line for `B2` with total `28.00` and a line for `C3` with total `15.00`. Change the threshold to four and run the query again.

## Syntax reference

| Construct | What it does | Shape |
| --- | --- | --- |
| Path expression | Select nodes from the input | `/orders/order[@id = "B2"]` |
| Variable | Give a value a name | `let $orders := /orders/order` |
| FLWOR | Iterate, bind, filter, order, and return items | `for $o in $orders order by $o/@id return $o` |
| XML constructor | Create an element and fill it with values | `<ids>{ $orders/@id ! string(.) }</ids>` |
| Map | Create a keyed collection | `map { "count": count($orders) }` |
| Array | Preserve a sequence as an array value | `array { $orders/@id ! string(.) }` |
| Function | Name an expression for reuse | `declare function local:total($q, $p) { $q * $p };` |

The clauses in the example are part of a FLWOR expression. Use the clauses that the query needs. For JSON output, put `declare option output:method "json";` in the query prolog and return a map or array.

## Further reference

- [XPath expressions](/reference/xpath) and the [sxml function catalog](/reference/#all-functions)
- [`fn:serialize`](/reference/fn/serialize) and [`fn:parse-json`](/reference/fn/parse-json)
- [Build an XML report from the compiler’s resolved tree](/book/query-the-calculation)
- [XQuery 4.0 language draft](https://qt4cg.org/specifications/xquery-40/xquery-40.html)
