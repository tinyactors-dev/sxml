<!-- Generated from docs/book/book.xml. -->

# Turn repeated rows into a loop

The straight-line emitter writes one assignment for every cell. That makes it easy to trace one formula, but the interest calculation appears hundreds of times. The optimized build puts every formula behind a function call, shares the functions where the rule repeats, and emits a loop for repeated rows. Both builds return a value for every cell. The base module is 104 lines, down from 1,839 in the straight-line translation.

## Find the pattern in the output

Compare the interest assignments for two consecutive rows. The opening balance moves down one row. The annual rate stays at `B3`.

```typescript
cells["D12"] = round(((cells["B12"] * cells["B3"]) / 12), 2)
cells["D13"] = round(((cells["B13"] * cells["B3"]) / 12), 2)
```

The optimized emitter renders each formula body with relative reads expressed using `row`. Identical bodies share one function, named for the first cell that uses it. In [`base/compiled.ts`](/book/listings?file=base%2Fcompiled.ts), cells `D11` through `D370` all call `formulaD11`.

```typescript
function formulaD11(row: number) {
  return round(((cells["B" + row] * cells["B3"]) / 12), 2)
}

// Inside evaluateCells, every row calls the same interest rule.
for (let row = 12; row <= 369; row += 1) {
  cells["B" + row] = formulaB12(row)
  cells["A" + row] = row - 10
  cells["D" + row] = formulaD11(row)
  cells["C" + row] = formulaC11(row)
  cells["E" + row] = formulaE11(row)
}
```

The `formula="true"` marker on a resolved cell distinguishes a literal value from a formula such as `=40`. A formula used by just one cell keeps literal addresses in its function. The functions read from the current `cells` object when the schedule calls them.

## Fold only rows that already run together

The resolver still decides the order. The stylesheet groups consecutive assignments for the same worksheet row, then compares them as if they were inside a loop. Cell addresses and eligible integer literals can move with `row`. A run forms when at least three consecutive rows render the same assignments in the same order.

Row 11 opens with the principal from `B2`. Near the end, the totals `D3` and `D4` interrupt the sequence before `E370`. Those statements stay in their original positions. The verifier also changes the formula in `D50` to check that a different row splits the loop.

The same principle applies to ranges. The old source listed 360 addresses for each total. When a resolved range consists of consecutive cells in one column, the emitter uses the first and last row to build the array. It keeps explicit reads for other ranges.

```typescript
function formulaD3() {
  return countPositive(columnValues("C", 11, 370))
}
function formulaD4() {
  return round(sum(columnValues("D", 11, 370)), 2)
}
```

## Run both translations

Run the XSLT below to see the compact module. The [previous chapter’s exercise](/book/generate-typescript#see-the-templates-write-typescript) runs the same stylesheet on the same tree with optimization disabled. Search the two results for `D12` or `columnValues`.

<BookExercise :config="{&quot;engine&quot;:&quot;xslt&quot;,&quot;program&quot;:&quot;&quot;,&quot;source&quot;:&quot;base\/program.xml&quot;,&quot;file&quot;:&quot;emit.xsl&quot;}" />

::: details Run in a terminal

```sh
sxml transform --param=optimize=no --output=naive.ts --force emit.xsl base/program.xml
sxml transform --output=compact.ts --force emit.xsl base/program.xml
wc -l -c naive.ts compact.ts
```

:::

The compiler tests compare both generated builds cell by cell and check that the cell order, summary, and schedule agree. Then the [spreadsheet comparison](/book/verify-results) checks those values against the independent LibreOffice results.

