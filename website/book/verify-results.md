<!-- Generated from docs/book/book.xml. -->

# Check the results against the workbook

Look at `E11` and `B12` again. The generated program carries the balance forward. We also need to check that it carried forward the right balance. For that, the book uses the worksheet values saved by LibreOffice Calc.

## Compare the cells for each scenario

Run the verifier from the extracted workbook directory. It builds both workbook variants, runs the same inputs through the compiled modules, and compares the calculated cells with the checked-in values in `expected/`.

Follow the comparisons in [`verify.sh`](/book/listings?file=verify.sh) and [`verify.mjs`](/book/listings?file=verify.mjs). See [`scenarios.json`](/book/listings?file=scenarios.json) for the inputs and [`expected/base-default.json`](/book/listings?file=expected%2Fbase-default.json) for the saved default result.

::: details Run in a terminal

```sh
./verify.sh
```

:::

The six comparisons include zero interest, a final partial payment, and two one-off payments. The verifier checks the numeric cells after payoff too. It compares numbers with an absolute tolerance of `1e-8` to allow small floating-point differences while catching a cent of error.

```text
base-default: 1807 cells matched
base-no-extra: 1807 cells matched
base-zero-interest: 1807 cells matched
base-final-partial: 1807 cells matched
one-off-month-12: 1809 cells matched
one-off-month-1: 1809 cells matched
```

To regenerate the expected values, run the following command with LibreOffice installed. The script writes each scenario into a temporary workbook, asks Calc to open and save it, and reads the cached numeric cells from the resulting worksheet XML. Once the recalculated values and MCP checks pass, the script copies the comparison files into `expected/`.

::: details Run in a terminal

```sh
./verify.sh --refresh-oracle
```

:::

## Find the first differing address

Try a deliberate one-cent mismatch. This example changes the local result map in memory so you can see the comparison at work. It uses the default workbook build from the previous chapter.

::: details Run in a terminal

```sh
node --input-type=module <<'JS'
import { readFileSync } from 'node:fs'
import { evaluateCells } from './build/compiled.js'

const expected = JSON.parse(readFileSync('expected/base-default.json', 'utf8'))
const actual = evaluateCells()
actual.D11 = 1000.01

const mismatch = Object.entries(actual).find(
  ([address, value]) => Math.abs(value - expected[address]) >= 1e-8
)
if (mismatch) {
  const [address, value] = mismatch
  console.log(address, value, expected[address])
}
JS
```

:::

```text
D11 1000.01 1000
```

When the mismatch is real, start at that address. Check the workbook formula, then the resolved cell in [`program.xml`](/book/listings?file=base%2Fprogram.xml), then the generated assignment. For an interest discrepancy, inspect the opening balance and rate before checking the runtime’s rounding. A later payoff or interest total might include the effect of that first divergence.

## Verify failures at the source

A comparison can show whether a supported formula computes the right value. The verifier also exercises three errors at the compiler entry point. A self-reference reports a cycle, a missing address reports who read it, and an unsupported function names the cell that uses it.

```text
Circular reference at Loan!D11
Unknown cell Loan!ZZ900 referenced by Loan!D11
Loan!D11 Unsupported call XMATCH#2
```

There is a positive fixture for the same front end. It stores `D11` and `D12` as a shared group and compares the generated TypeScript with the original build. For your next compiler change, give the agent a formula and the expected workbook result, plus a case that should produce a diagnostic. Ask it which tree or pass needs to change.

Part III begins by [checking the interface with XSD](/book/validate-the-interface). The form and the agent tool then use the same generated module whose cells you just checked.

