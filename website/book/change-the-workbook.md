<!-- Generated from docs/book/book.xml. -->

# Change the workbook with an agent

Suppose someone wants to model a bonus they can put toward the loan in one month. Add a month and amount to the spreadsheet, then rebuild. The browser and the agent tool will both pick up the new inputs from the generated module. The repeating extra payment should still work as before.

## Write the change as a spreadsheet test

Give an agent the original `loan.xlsx` and the following acceptance cases. Keep the principal, rate, term, and $200 recurring extra at their defaults. Check the payoff and total interest in `D3` and `D4`.

- With a one-off amount of zero, the original result holds at month 269 and $158,889.34 in interest.
- With $500 in month 12, the month-12 payment becomes $1,988.37. Payoff moves to month 268 and interest totals $157,939.56.
- With $2,500 in month 1, the first payment becomes $3,988.37. Payoff moves to month 263 and interest totals $153,865.81.

Use [the prepared workbook](/book/assets/loan-one-off.xlsx) to follow along, or ask the agent to make the change on a copy of the spreadsheet and save it as `loan-one-off.xlsx`. If you want a reviewable change to the example generator, ask it to work in [`workbook.xq`](/book/listings?file=workbook.xq) and regenerate with `./make-workbook.sh loan-one-off.xlsx one-off`.

## Add the rule where payments are calculated

Give `B6` and `B7` the names `ExtraMonth` and `ExtraAmount`, with defaults of 12 and 500. Expose them as `extraMonth` and `extraAmount` in [`interface-one-off.xml`](/book/listings?file=interface-one-off.xml). In the regular-payment branch of `C11`, add `IF(A11=$B$6,$B$7,0)` inside the sum for the payment. Keep the balance cap, the paid-off check, and the final-term branch. Fill the formula down through `C370`.

The month reference moves with the row. The two input references stay fixed. In row 22, `A22` is 12, so that row reads the extra amount. The next row carries forward the lower closing balance. The formula uses operations and references the compiler already knows.

```sh
./compile.sh loan-one-off.xlsx interface-one-off.xml one-off
sxml xpath --context-item=one-off/program.xml --method=xml '//cell[@id="C22"]'
```

Find the new `IF` in that resolved cell. It compares a read of `A22` with a read of `B6`. Its true branch reads `B7` and its false branch is zero. You can compare the full [`original tree`](/book/listings?file=base%2Fprogram.xml) and [`one-off tree`](/book/listings?file=one-off%2Fprogram.xml) in the listings. The two extra inputs also appear in [`the emitted TypeScript`](/book/listings?file=one-off%2Fcompiled.ts).

## Run the new version through both interfaces

Open [the one-off app](/book/assets/calculator.html?variant=one-off){target=_self}, or add `?variant=one-off` to the local calculator URL after rebuilding. Set the one-off amount to zero and check it against the original. Then try $2,500 in month 1 and check both the first payment and the summary.

Start the tool from `one-off/server.mjs` and rediscover it to see the new inputs. Its source is identical to the base server. It imports the generated module beside it. The following local conversation makes discovery and the three acceptance cases repeatable.

```sh
node one-off/server.mjs <<'NDJSON'
{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25"}}
{"jsonrpc":"2.0","method":"notifications/initialized"}
{"jsonrpc":"2.0","id":2,"method":"tools/list"}
{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"compare_payments","arguments":{"scenarios":[{"extraAmount":0},{},{"extraMonth":1,"extraAmount":2500}]}}}
NDJSON
```

To compare the modules in your extracted directory with the checked-in spreadsheet results, make the base conversation transcript and run the verifier on those builds.

```sh
node base/server.mjs < mcp-cases.ndjson > replies.ndjson
node verify.mjs . expected
```

The two one-off fixtures check the computed cells for month 12 and month 1. If a result drifts, find the first address that differs and follow it from the formula to the resolved tree to the emitted assignment. This lets you ask an agent to investigate a specific cell with a concrete expected value.

## Decide where the next change belongs

When a change adds a rule the worksheet language already expresses, edit the worksheet and rebuild. When a real spreadsheet needs an unsupported function, give the agent a small spreadsheet with the new formula, an answer recalculated in LibreOffice, and the compiler diagnostic. Ask for the smallest compiler change that passes the new example and preserves the old ones.

The payoff of building a compiler is that a decision can live in the language where it is easiest to express and review. A spreadsheet cell carries a business rule. An interface tree says what callers can see. The compiler turns both into executable code and gives you intermediate trees to inspect when a result surprises you. The same approach works when the source is a policy file, a query, or another language an agent can turn into a tree.

