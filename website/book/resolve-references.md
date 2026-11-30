<!-- Generated from docs/book/book.xml. -->

# Make every reference explicit

Select `D11` in the worksheet. The interest formula reads `B11` for the opening balance and `$B$3` for the annual rate. Select `D12`. The balance reference has moved down a row. The dollar signs pin the rate to column B and row 3.

<Worksheet formula-view />

## Resolve a copied formula

Consider the shared-formula fixture in [`compiler-fixture.xq`](/book/listings?file=compiler-fixture.xq). It stores the text in `D11` and gives `D12` a reference to the shared formula with the same `si` value. Both representations carry enough information to compute the second row’s interest.

```xml
<m:c r="D11">
  <m:f t="shared" si="7" ref="D11:D12">ROUND(B11*$B$3/12,2)</m:f>
</m:c>
<m:c r="D12">
  <m:f t="shared" si="7"/>
</m:c>
```

The resolver looks up the original formula and computes the offset from its cell to the cell that uses it. For `D12`, that offset is zero columns and one row. It applies each part of the offset only where the corresponding coordinate is relative. In `B$3`, for example, the row is fixed and the column can move.

## Inspect the resolved program

The build reads the workbook and interface, writes [`program.xml`](/book/listings?file=base%2Fprogram.xml), and generates the executable module. Inspect one cell in the intermediate tree, which the browser loads from the compiled example.

```xpath
//cell[@id="D11"]
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;\/\/cell[@id=\&quot;D11\&quot;]&quot;,&quot;source&quot;:&quot;base\/program.xml&quot;,&quot;method&quot;:&quot;xml&quot;}" />

::: details Run in a terminal

```sh
./compile.sh loan.xlsx interface-base.xml build
sxml xpath --context-item=build/program.xml --method=xml '//cell[@id="D11"]'
```

:::

```xml
<cell id="D11" formula="true">
  <call name="ROUND">
    <binary op="/">
      <binary op="*">
        <read cell="B11"/>
        <read cell="B3"/>
      </binary>
      <number>12</number>
    </binary>
    <number>2</number>
  </call>
</cell>
```

The two `read` nodes now contain concrete destinations. The product is the left child of the division. The workbook’s `ROUND` call has two children in argument order. With the rewrite complete, the same tree tells us what the calculation does and what it reads.

## Schedule the cells before they are read

Each `read` gives us a dependency. Out of the cells below, `D11` needs `B3` and `B11`. The payment in `C11` uses that interest. The closing balance in `E11` uses both, and the next row opens with that closing balance. Ask XPath to show these cells in the order they appear in the generated program.

```xpath
string-join(//cell[@id=("B3","B11","D11","C11","E11","B12")]/@id, " → ")
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;string-join(\/\/cell[@id=(\&quot;B3\&quot;,\&quot;B11\&quot;,\&quot;D11\&quot;,\&quot;C11\&quot;,\&quot;E11\&quot;,\&quot;B12\&quot;)]\/@id, \&quot; → \&quot;)&quot;,&quot;source&quot;:&quot;base\/program.xml&quot;}" />

::: details Run in a terminal

```sh
sxml xpath --context-item=build/program.xml   'string-join(//cell[@id=("B3","B11","D11","C11","E11","B12")]/@id, " → ")'
```

:::

```text
"B3 → B11 → D11 → C11 → E11 → B12"
```

This is their evaluation order with the other cells omitted. `B3` and `B11` can each be read by `D11` once both have been evaluated. The walk in [`compile.xq`](/book/listings?file=compile.xq) visits the dependencies first and appends each finished cell once. A visit to a cell already on the current path identifies a cycle. A reference outside the cell map gives the compiler both the missing address and the address that named it.

A range contributes dependencies too. The payoff count in `D3` reads `C11:C370`. Query the first read, the number of reads, and the last read to see how the compiler expanded the range.

```xpath
let $reads := //cell[@id="D3"]//range/read
   return string-join(($reads[1]/@cell, count($reads), $reads[last()]/@cell), " ")
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;let $reads := \/\/cell[@id=\&quot;D3\&quot;]\/\/range\/read\n   return string-join(($reads[1]\/@cell, count($reads), $reads[last()]\/@cell), \&quot; \&quot;)&quot;,&quot;source&quot;:&quot;base\/program.xml&quot;}" />

::: details Run in a terminal

```sh
sxml xpath --context-item=build/program.xml   'let $reads := //cell[@id="D3"]//range/read
   return string-join(($reads[1]/@cell, count($reads), $reads[last()]/@cell), " ")'
```

:::

```text
"C11 360 C370"
```

The lowerer expands the cells in row order. That gives the scheduler a dependency on each payment and gives the emitter a sequence of reads it can turn into an array. With the order fixed, you can [query the resolved tree](/book/query-the-calculation) to see what the calculation depends on.

