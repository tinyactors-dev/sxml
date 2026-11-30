<!-- Generated from docs/book/book.xml. -->

# Open the workbook

SpreadsheetML is the part of Office Open XML that describes spreadsheets. An `.xlsx` file is a ZIP package holding separate files for the workbook, its sheets, and related data. The workbook lists sheet names. A relationships file maps those names’ IDs to worksheet files. Inside each worksheet, `sheetData` holds rows and cells. Start there and work back to the package.

## How SpreadsheetML works

Start with a two-row sheet. Select a number or the formula cell to see which XML element represents it. The XML shown here is the `sheetData` inside a SpreadsheetML `worksheet`.

<SpreadsheetDiagram :rows="[{&quot;number&quot;:&quot;1&quot;,&quot;cells&quot;:[{&quot;address&quot;:&quot;A1&quot;,&quot;value&quot;:&quot;8&quot;,&quot;formula&quot;:&quot;&quot;},{&quot;address&quot;:&quot;B1&quot;,&quot;value&quot;:&quot;4&quot;,&quot;formula&quot;:&quot;&quot;}]},{&quot;number&quot;:&quot;2&quot;,&quot;cells&quot;:[{&quot;address&quot;:&quot;B2&quot;,&quot;value&quot;:&quot;12&quot;,&quot;formula&quot;:&quot;A1+B1&quot;}]}]" />

- `row r="1"` is row 1. Its `c` children give the addresses and contents of the cells that were stored.
- `c r="B2"` gives the full cell address. The empty `A2` can be omitted, so the position of a `c` within its row does not tell you its column.
- `f` stores `A1+B1` without the leading equals sign. The saved `v` is 12, the result the spreadsheet last calculated. In `A1`, `v` is the literal input 8.

Here are the three files this example follows. Each path is relative to the root of the package.

```text
loan.xlsx
└── xl/
    ├── workbook.xml            names the sheets
    ├── _rels/workbook.xml.rels  maps IDs to file paths
    └── worksheets/sheet1.xml   stores the grid
```

The tiny grid uses numeric cells. SpreadsheetML can also store text inline or point to a shared string table, and it uses a cell’s `t` attribute to mark types such as booleans and errors. Styles live separately, so a cell can display currency even when its stored value is a plain number.

The compiler reads `f` when a formula exists, so it can recalculate when an input changes. Files inside the ZIP package tell it which sheet contains this grid. Start with the workbook’s list of sheets.

Run any example on this page in your browser. The workbook parts are already loaded for you. Open *Input XML* if you want to inspect or edit the data the expression runs on.

Select a cell to inspect it in the formula bar. Choose *Show formulas* to see the formulas in the grid.

<Worksheet />

## Follow the sheet relationship

The workbook part names the sheets and gives each sheet a relationship ID. Read the name and ID in [`xl/workbook.xml`](/book/listings?file=xl%2Fworkbook.xml).

```xpath
//*:sheet ! concat(@name, "  ", @*:id)
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;\/\/*:sheet ! concat(@name, \&quot;  \&quot;, @*:id)&quot;,&quot;source&quot;:&quot;xl\/workbook.xml&quot;}" />

::: details Run in a terminal

```sh
unzip -p loan.xlsx xl/workbook.xml > workbook.xml
sxml xpath --context-item=workbook.xml '//*:sheet ! concat(@name, "  ", @*:id)'
```

:::

```text
"Loan  rId1"
```

Look up that ID in the workbook’s relationships part, [`xl/_rels/workbook.xml.rels`](/book/listings?file=xl%2F_rels%2Fworkbook.xml.rels).

```xpath
//*:Relationship[@Id="rId1"]/@Target/string()
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;\/\/*:Relationship[@Id=\&quot;rId1\&quot;]\/@Target\/string()&quot;,&quot;source&quot;:&quot;xl\/_rels\/workbook.xml.rels&quot;}" />

::: details Run in a terminal

```sh
unzip -p loan.xlsx xl/_rels/workbook.xml.rels > relationships.xml
sxml xpath --context-item=relationships.xml '//*:Relationship[@Id="rId1"]/@Target/string()'
```

:::

```text
"worksheets/sheet1.xml"
```

The target is relative to [`xl/workbook.xml`](/book/listings?file=xl%2Fworkbook.xml), so the package member is [`xl/worksheets/sheet1.xml`](/book/listings?file=xl%2Fworksheets%2Fsheet1.xml). An ID such as `rId1` is local to its relationship file. The workbook compiler checks the sheet name and relationship before reading its supported worksheet part.

## Read the first payment row

```xpath
//*:row[@r = "11"]/*:c
  ! concat(@r, "  ", string((*:f, *:v)[1]))
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;\/\/*:row[@r = \&quot;11\&quot;]\/*:c\n  ! concat(@r, \&quot;  \&quot;, string((*:f, *:v)[1]))&quot;,&quot;source&quot;:&quot;xl\/worksheets\/sheet1.xml&quot;}" />

::: details Run in a terminal

```sh
unzip -p loan.xlsx xl/worksheets/sheet1.xml > sheet.xml
sxml xpath --context-item=sheet.xml '//*:row[@r = "11"]/*:c
  ! concat(@r, "  ", string((*:f, *:v)[1]))'
```

:::

```text
"A11  1"
"B11  B2"
"C11  IF(B11=0,0,IF(A11>=$B$4,ROUND(B11+D11,2),MIN(ROUND(B11+D11,2),ROUND($D$2+$B$5,2))))"
"D11  ROUND(B11*$B$3/12,2)"
"E11  MAX(0,ROUND(B11+D11-C11,2))"
```

Each cell is a `c` element with its address in `r`. The XPath name test `*:c` matches the local name in any namespace. Here it lets us read the worksheet without depending on the prefix the spreadsheet chose. The compiler uses the full SpreadsheetML namespace when it reads the file.

The query takes the formula child `f` first and falls back to the value child `v`. Row 11 shows the distinction. `A11` stores the number 1. `B11` reads `B2` for the opening balance. `D11` multiplies that balance by the annual rate in `B3`, divides by twelve, and rounds to cents. A saved workbook may also contain a cached `v` alongside `f`. To compile the workbook, we need the formula that will run again when an input changes.

## Find the inputs by name

```xpath
//*:definedName[@name = ("Principal","AnnualRate","MonthlyExtra")] ! concat(@name," = ",string(.))
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;\/\/*:definedName[@name = (\&quot;Principal\&quot;,\&quot;AnnualRate\&quot;,\&quot;MonthlyExtra\&quot;)] ! concat(@name,\&quot; = \&quot;,string(.))&quot;,&quot;source&quot;:&quot;xl\/workbook.xml&quot;}" />

::: details Run in a terminal

```sh
sxml xpath --context-item=workbook.xml   '//*:definedName[@name = ("Principal","AnnualRate","MonthlyExtra")] ! concat(@name," = ",string(.))'
```

:::

```text
"Principal = Loan!$B$2"
"AnnualRate = Loan!$B$3"
"MonthlyExtra = Loan!$B$5"
```

[`interface-base.xml`](/book/listings?file=interface-base.xml) refers to these names. When the compiler resolves `MonthlyExtra`, it finds `B5`. In the web app, changing the field bound to that name supplies a new value for that cell.

You can now extract a formula and identify which file gives a cell its meaning. Next, [give the formula a grammar](/book/formula-grammar) so the compiler can find its reads and operators without relying on string searches.

