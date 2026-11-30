<!-- Generated from docs/book/book.xml. -->

# Check the results against the workbook

A compiler can produce valid TypeScript and still calculate the wrong payment. Run the workbook in a second engine to get expected results, then compare those values to the generated calculation.

## Compare every calculated cell

`scenarios.json` contains six inputs. They include no extra payments, zero interest, a final partial payment, and two one-off payments. Recalculate those workbooks in LibreOffice Calc. For each run, read the saved cell values from the worksheet XML into a map keyed by address.

```sh
./verify.sh
```

The checked-in expected values come from LibreOffice Calc. The test walks every compiled numeric cell, including rows beyond payoff, in both workbook variants. It reports the scenario and address of the first difference. Open that address in the spreadsheet and in `program.xml` to find the pass that needs work.

To recalculate the comparison values yourself, install LibreOffice and run the following command. The script updates each workbook in a temporary directory. It copies the new expected values into `expected/` only after both the calculations and the MCP replay agree.

```sh
./verify.sh --refresh-oracle
```

## Check what the compiler rejects

One fixture converts two ordinary formulas into an OOXML shared group and requires identical generated TypeScript. Three more fixtures introduce a self-reference, a missing cell, and an unsupported function. Each must fail with a cell-specific report.

When an agent adds a formula feature, give it one workbook that computes the new value in the spreadsheet and another case it should reject. Keep the existing cases. They tell you whether a change in a shared pass affected older inputs.

