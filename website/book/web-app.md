<!-- Generated from docs/book/book.xml. -->

# Build the web app

Put the loan calculation on a page someone can use without opening a spreadsheet. In [the generated app](/book/assets/calculator.html){target=_self}, change *Extra each month* from 200 to 400. The payoff moves from month 269 to month 216, and the table now ends at month 216. The code that produced those numbers is the module you checked against LibreOffice in [Part II](/book/verify-results).

## Give the page an interface

The sheet contains hundreds of cells. The page asks for four numbers. [`interface-base.xml`](/book/listings?file=interface-base.xml) declares which named ranges a caller may supply, which results to show, and which columns make up the schedule. Start with the entry for the recurring extra payment.

```xml
<input name="MonthlyExtra" key="monthlyExtra" label="Extra each month ($)" minimum="0" maximum="10000000" step="0.01"/>
```

`MonthlyExtra` is the name in the spreadsheet. The compiler resolves it to `B5`. `monthlyExtra` is the key a caller can set. The emitter takes the default from the value in `B5` and publishes it with the label and bounds in [`base/compiled.js`](/book/listings?file=base%2Fcompiled.js). The output works in the other direction. The name `PayoffMonth` resolves to `D3`, whose computed value leaves the module as `summary.payoffMonth`.

## Send inputs in and render results out

[`calculator.html`](/book/listings?file=calculator.html) supplies an empty form and table. [`browser.js`](/book/listings?file=browser.js) reads `inputs` to create and set the number fields. On a valid edit it reads their numeric values and passes an object to `calculate`. You can make that same call from Node.js. Run this from the directory where you extracted the examples.

::: details Run in a terminal

```sh
node --input-type=module <<'JS'
import { calculate } from './base/compiled.js'
const { summary, schedule } = calculate({ monthlyExtra: 400 })
console.log(summary.payoffMonth, summary.totalInterest)
console.log(schedule.length, schedule[0].payment, schedule.at(-1).closing)
JS
```

:::

```text
216 124307.81
216 1688.37 0
```

The first line gives the payoff month and total interest. The second gives the number of displayed rows, the first payment, and the final balance. The module uses spreadsheet defaults for omitted fields. The page uses the output and column labels to render the result and formats currency for display. It has enough information to display a row without knowing the formula behind any column.

Try setting *Term (months)* to zero. The form shows a validation message and leaves the last valid result visible. The compiled module also checks the supplied values in [`runtime.ts`](/book/listings?file=runtime.ts), so its validation applies when the caller is a command-line script or tool.

## Rebuild with a new label

Write an XQuery update that changes the label in a copy of the interface. Run it against the supplied XML and look for the new label on the `MonthlyExtra` entry.

```xquery
copy $doc := .
    modify replace value of node $doc/interface/input[@name="MonthlyExtra"]/@label
      with "Recurring extra payment ($)"
    return $doc
```

<BookExercise :config="{&quot;engine&quot;:&quot;xquery&quot;,&quot;program&quot;:&quot;copy $doc := .\n    modify replace value of node $doc\/interface\/input[@name=\&quot;MonthlyExtra\&quot;]\/@label\n      with \&quot;Recurring extra payment ($)\&quot;\n    return $doc&quot;,&quot;method&quot;:&quot;xml&quot;,&quot;source&quot;:&quot;interface-base.xml&quot;}" />

::: details Run in a terminal

```sh
sxml xquery --context-item=interface-base.xml --output=interface-label.xml --force \
  --expression='copy $doc := .
    modify replace value of node $doc/interface/input[@name="MonthlyExtra"]/@label
      with "Recurring extra payment ($)"
    return $doc'
./compile.sh loan.xlsx interface-label.xml base
```

:::

The result keeps the original input key and bounds. If you rebuild locally and reload the calculator, the new label appears and entering 400 still gives 216 months. Next, [turn the schedule into a chart](/book/plot-the-payments).

