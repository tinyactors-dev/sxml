<!-- Generated from docs/book/book.xml. -->

# Run the workbook three ways

Start with a question you can answer in all three interfaces. If you pay an extra 400 each month instead of 200, how much sooner does this workbook say the loan will be paid off?

## Change one input in the spreadsheet

Download [the loan workbook](/book/assets/loan.xlsx) and open it in Excel or LibreOffice Calc. Open the sheet named `Loan`. The starting principal is 240,000 and the annual rate is 0.05, or 5%. The term is 360 months. Cell `B5` holds the recurring extra payment.

- At 200 extra per month, `D3` shows payoff in month 269 and `D4` shows total interest of 158,889.34.
- At 400 extra per month, `D3` shows month 216 and `D4` shows 124,307.81.

The workbook calculates the scheduled payment of 1,288.37 in `D2` from the principal, rate, and term. It uses the extra payment when it computes how much to pay that month and what balance carries forward.

## Make the same change in the browser

Open [the generated app](/book/assets/calculator.html){target=_self} and change *Extra each month* from 200 to 400. Compare the summary with the spreadsheet. Then look at the first row of the schedule. With 400 extra, it shows a payment of 1,688.37, interest of 1,000.00, and a closing balance of 239,311.63. The table ends at month 216.

The browser calls code generated from the workbook. Both the summary and the table come from that calculation. When the input changes, the browser supplies a new number to the same compiled program.

## Compare three scenarios through a tool

[Download and extract the examples](/book/assets/workbook-compiler.tar.gz). They include the compiled program, the local server, and [`mcp-cases.ndjson`](/book/listings?file=mcp-cases.ndjson), a file with one JSON message per line. From the extracted directory, run the conversation with Node.js.

```sh
node base/server.mjs < mcp-cases.ndjson
```

Find the reply with `"id":3`. The request sent three extra payments in order: 0, 200, and 400. This is its `result.structuredContent.results`, formatted for reading.

```json
[
  {"scenario":1,"scheduledPayment":1288.37,"payoffMonth":360,"totalInterest":223814.85},
  {"scenario":2,"scheduledPayment":1288.37,"payoffMonth":269,"totalInterest":158889.34},
  {"scenario":3,"scheduledPayment":1288.37,"payoffMonth":216,"totalInterest":124307.81}
]
```

Scenario 3 pays off 53 months earlier than scenario 2. The agent can compare the scenarios using the returned numbers. You can now check its answer in the spreadsheet or the app. The reply with `"id":4` contains an error because that request tries a term of zero months.

## Before you open the workbook package

Keep the original `loan.xlsx` from the download so the later examples start from the same inputs. The next two chapters use the sxml CLI and `unzip`. [Get sxml 0.4.0](https://github.com/tinyactors-dev/sxml/releases/tag/v0.4.0), put it on your path, and check the installation.

```sh
sxml --version
```

Use `SXML` to point the build scripts at a particular executable. Later chapters also use `zip`, Node.js, and `tsc`, the TypeScript compiler. You can run the comparison with the included fixtures. LibreOffice is needed to recalculate those fixtures.

Next, [open the workbook package](/book/open-the-workbook) and find the formula behind the first interest charge.

