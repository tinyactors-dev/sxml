<!-- Generated from docs/book/book.xml. -->

# Draw a payment chart with SVG

The calculator already returns every monthly closing balance. Feed those values into another pass to draw how quickly the loan balance falls. The two lines use the same loan with $200 and $400 in recurring extra payments.

![Outstanding balance over time. With $200 extra each month the balance reaches zero in month 269. With $400 extra it reaches zero in month 216.](/book/assets/payments.svg)

Try changing the same inputs in [the calculator](/book/assets/calculator.html){target=_self}. Its live SVG shows the balance for the current schedule. The horizontal axis spans the full loan term so you can see the endpoint move when you increase the extra payment. [`browser.js`](/book/listings?file=browser.js) draws the plot from the same rows it sends to the table.

## Turn rows into points

[`payment-data.mjs`](/book/listings?file=payment-data.mjs) calls the compiled workbook twice. For each run it prepends the opening balance as month zero, then collects one closing balance per month. XQuery reads those JSON arrays with `json-doc`. The `$x` function scales a month to a position across the plot. The `$y` function maps zero to the bottom and the original principal to the top, because SVG coordinates grow downward.

```xquery
let $points := string-join(
  for $balance at $position in $scenario?balances?*
  return $x($position - 1) || "," || $y($balance),
  " "
)
```

That string goes into the `points` attribute of an SVG `polyline`. The same query creates the labels, grid lines, and payoff markers. The [`full query`](/book/listings?file=payment-chart.xq) declares the SVG namespace as its default element namespace, so its XML constructors produce a document the browser can display as an image.

## Generate the image yourself

<BookExercise :config="{&quot;engine&quot;:&quot;xquery&quot;,&quot;program&quot;:&quot;&quot;,&quot;file&quot;:&quot;payment-chart.xq&quot;,&quot;resources&quot;:[&quot;payments.json&quot;],&quot;variables&quot;:{&quot;data&quot;:&quot;payments.json&quot;}}" />

::: details Run in a terminal

```sh
node payment-data.mjs > payments.json
sxml xquery --param="data=$PWD/payments.json" --output=payments.svg --force payment-chart.xq
```

:::

Run the query to see the SVG elements, then change *Balance left to pay* in the query and run it again. In the terminal recipe, changing 400 to 600 in `payment-data.mjs` changes the line and its payoff label together.

