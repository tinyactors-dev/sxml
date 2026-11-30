<!-- Generated from docs/book/book.xml. -->

# Change the workbook with an agent

The workbook already supports a recurring extra payment. Add a second rule that pays a one-off amount in a specific month. With the default recurring payment unchanged, add 500 in month 12. The one-off variant pays off in month 268 and totals 157,939.56 in interest.

## Make the change at its source

Open [the edited workbook](/book/assets/loan-one-off.xlsx) or compare it with the original. The rules live in the payment column. Cells `B6` and `B7` hold the month and amount. Their defined names are `ExtraMonth` and `ExtraAmount`. The interface file exposes both.

In each payment formula, add `IF(A11=$B$6,$B$7,0)` to the scheduled and recurring payments, with the row number filled down through the schedule. Keep the cap at the outstanding balance plus interest. The same `IF` and reference rules are already in the compiler, so the workbook change can go through the existing passes.

```sh
./compile.sh loan-one-off.xlsx interface-one-off.xml one-off
node --input-type=module -e 'import {calculate} from "./one-off/compiled.js"; console.log(calculate().summary)'
```

Open [the rebuilt app](/book/assets/calculator.html?variant=one-off). It has the two new fields. The same server works with the compiled one-off module and its metadata. Ask for the 500 payment in month 12 and a 2,500 payment in month 1, then verify the reported results using the book’s two comparison cases.

## Give the agent a compiler task

For a further exercise, choose a formula that the compiler rejects. Give the agent the workbook, its expected result from the spreadsheet, and the compiler’s diagnostic. Ask it to decide whether the grammar, the resolved tree, the emitter, or the runtime needs a change. Review the smallest new tree and the test that checks it. Run the original workbook again before treating the new feature as finished.

