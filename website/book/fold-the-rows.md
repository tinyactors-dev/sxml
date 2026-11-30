<!-- Generated from docs/book/book.xml. -->

# Turn repeated rows into a loop

The straight-line emitter writes one assignment for every cell. That makes it easy to trace one formula, but the generated interest calculation appears hundreds of times. The default build now emits 87 lines for the base workbook, down from 1,839. The one-off build goes from 1,841 to 97. Both still return a value for every cell.

## Find the pattern in the output

Compare the interest assignments for two consecutive rows. The opening balance moves down one row. The annual rate stays at `B3`.

```typescript
cells["D12"] = round(((cells["B12"] * cells["B3"]) / 12), 2)
cells["D13"] = round(((cells["B13"] * cells["B3"]) / 12), 2)
```

The optimized output renders the moving addresses using `row`. This excerpt from [`base/compiled.ts`](/book/listings?file=base%2Fcompiled.ts) also shows how the opening balance reads the preceding row and how the month number follows the row number.

```typescript
for (let row = 12; row <= 369; row += 1) {
  cells["B" + row] = cells["E" + (row - 1)]
  cells["A" + row] = row - 10
  cells["D" + row] = round(((cells["B" + row] * cells["B3"]) / 12), 2)
  // Payment and closing balance follow in the same iteration.
}
```

## Fold only rows that already run together

The resolver still decides the order. The stylesheet groups consecutive assignments for the same worksheet row, then renders each group as if it had a loop variable. For reads in the current or preceding row, it substitutes `row` or `row - 1`. Other reads stay literal. An eligible integer cell becomes an offset from `row`. A run can form only when at least three consecutive rows render the exact same body, including the order of the assignments.

Row 11 opens with the principal from `B2`. Near the end, the totals `D3` and `D4` interrupt the sequence before `E370`. Those statements stay in their original positions. The verifier also changes the formula in `D50` to check that a different row splits the loop.

The same principle applies to ranges. The old source listed 360 addresses for each total. When a resolved range consists of consecutive cells in one column, the emitter uses the first and last row to build the array. It keeps explicit reads for other ranges.

```typescript
cells["D3"] = countPositive(columnValues("C", 11, 370))
cells["D4"] = round(sum(columnValues("D", 11, 370)), 2)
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

