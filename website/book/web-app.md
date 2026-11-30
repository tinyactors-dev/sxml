<!-- Generated from docs/book/book.xml. -->

# Build the web app

Open [the generated app](/book/assets/calculator.html) and change the recurring extra payment from 200 to 400. The payoff changes from month 269 to month 216. The table ends at the new payoff.

## Generate the interface

The workbook’s named ranges give the compiler stable names. The interface file says which ranges to expose and gives each one a label, bounds, and a default step for the browser. The compile pass resolves those names to addresses alongside the formulas. The emitter writes the resolved metadata into the same module as the calculation.

```xml
<?xml version="1.0" encoding="UTF-8"?>
<interface>
  <input name="Principal" key="principal" label="Principal ($)" minimum="1" maximum="10000000" step="0.01"/>
  <input name="AnnualRate" key="annualRate" label="Annual rate (0.05 = 5%)" minimum="0" maximum="0.3" step="0.0001"/>
  <input name="TermMonths" key="termMonths" label="Term (months)" minimum="1" maximum="360" step="1"/>
  <input name="MonthlyExtra" key="monthlyExtra" label="Extra each month ($)" minimum="0" maximum="10000000" step="0.01"/>
  <output name="ScheduledPayment" key="scheduledPayment" label="Scheduled payment"/>
  <output name="PayoffMonth" key="payoffMonth" label="Payoff month"/>
  <output name="TotalInterest" key="totalInterest" label="Total interest"/>
  <schedule start="11" end="370">
    <column letter="A" key="month" label="Month"/>
    <column letter="B" key="opening" label="Opening balance"/>
    <column letter="C" key="payment" label="Payment"/>
    <column letter="D" key="interest" label="Interest"/>
    <column letter="E" key="closing" label="Closing balance"/>
  </schedule>
</interface>
```

[Open `interface-base.xml` in Source listings](/book/listings?file=interface-base.xml)

[`browser.js`](/book/listings?file=browser.js) turns the compiled metadata into form fields. The version it imports is [`base/compiled.js`](/book/listings?file=base%2Fcompiled.js).

The browser imports the module, renders a number field for each input, and lets the user edit those fields. On each valid edit it calls `calculate`. The same call returns a summary and the rows for the amortization table.

Change the label for `MonthlyExtra` in the interface and rebuild. You can see the new label in the emitted module. A label change changes presentation. A formula change changes calculation. Both are visible in the generated diff.

## Run it on your machine

The download includes the compiled `base/` and `one-off/` modules beside `calculator.html`. Serve that directory over HTTP with any static server. For example, if you have Python installed, run this and open the printed address with `/calculator.html` appended.

```sh
python3 -m http.server 8000 --bind 127.0.0.1
```

Rebuild into `base` with `./compile.sh loan.xlsx interface-base.xml base` and reload. The page still imports the same module path.

