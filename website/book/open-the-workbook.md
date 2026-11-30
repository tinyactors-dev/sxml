<!-- Generated from docs/book/book.xml. -->

# Open the workbook

In the previous chapter, the first payment included 1,000 in interest. Here we’ll find where that number comes from. Stay in the extracted example directory and use the original `loan.xlsx`.

## From a grid to XML

Start with a two-row sheet. Select a number or the formula cell to see which XML element represents it. The XML shown here is the `sheetData` inside a SpreadsheetML `worksheet`.

<SpreadsheetDiagram :rows="[{&quot;number&quot;:&quot;1&quot;,&quot;cells&quot;:[{&quot;address&quot;:&quot;A1&quot;,&quot;value&quot;:&quot;8&quot;,&quot;formula&quot;:&quot;&quot;},{&quot;address&quot;:&quot;B1&quot;,&quot;value&quot;:&quot;4&quot;,&quot;formula&quot;:&quot;&quot;}]},{&quot;number&quot;:&quot;2&quot;,&quot;cells&quot;:[{&quot;address&quot;:&quot;B2&quot;,&quot;value&quot;:&quot;12&quot;,&quot;formula&quot;:&quot;A1+B1&quot;}]}]" />

- `row r="1"` is row 1. Its `c` children give the addresses and contents of the cells that were stored.
- `c r="B2"` gives the full cell address. The empty `A2` can be omitted, so the position of a `c` within its row does not tell you its column.
- `f` stores `A1+B1` without the leading equals sign. The saved `v` is 12, the result the spreadsheet last calculated. In `A1`, `v` is the literal input 8.

The compiler reads `f` when a formula exists, so it can recalculate when an input changes. Files inside the ZIP package tell it which sheet contains this grid. Start with the workbook’s list of sheets.

Select a cell to inspect it in the formula bar. Choose *Show formulas* to see the formulas in the grid.

<Worksheet />

## Follow the sheet relationship

An `.xlsx` file is a ZIP package. The workbook part names the sheets. It points to each worksheet through a relationship ID. Read the name and ID in [`xl/workbook.xml`](/book/listings?file=xl%2Fworkbook.xml).

```sh
unzip -p loan.xlsx xl/workbook.xml > workbook.xml
sxml xpath --context-item=workbook.xml '//*:sheet ! concat(@name, "  ", @*:id)'
```

```text
"Loan  rId1"
```

Look up that ID in the workbook’s relationships part, [`xl/_rels/workbook.xml.rels`](/book/listings?file=xl%2F_rels%2Fworkbook.xml.rels).

```sh
unzip -p loan.xlsx xl/_rels/workbook.xml.rels > relationships.xml
sxml xpath --context-item=relationships.xml '//*:Relationship[@Id="rId1"]/@Target/string()'
```

```text
"worksheets/sheet1.xml"
```

The target is relative to [`xl/workbook.xml`](/book/listings?file=xl%2Fworkbook.xml), so the package member is [`xl/worksheets/sheet1.xml`](/book/listings?file=xl%2Fworksheets%2Fsheet1.xml). An ID such as `rId1` is local to its relationship file. The workbook compiler checks the sheet name and relationship before reading its supported worksheet part.

## Read the first payment row

```sh
unzip -p loan.xlsx xl/worksheets/sheet1.xml > sheet.xml
sxml xpath --context-item=sheet.xml   '//*:c[@r = ("A11","B11","C11","D11","E11")] ! concat(@r, "  ", string((*:f, *:v)[1]))'
```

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

```sh
sxml xpath --context-item=workbook.xml   '//*:definedName[@name = ("Principal","AnnualRate","MonthlyExtra")] ! concat(@name," = ",string(.))'
```

```text
"Principal = Loan!$B$2"
"AnnualRate = Loan!$B$3"
"MonthlyExtra = Loan!$B$5"
```

[`interface-base.xml`](/book/listings?file=interface-base.xml) refers to these names. When the compiler resolves `MonthlyExtra`, it finds `B5`. In the web app, changing the field bound to that name supplies a new value for that cell.

You can now extract a formula and identify which file gives a cell its meaning. Next, [give the formula a grammar](/book/formula-grammar) so the compiler can find its reads and operators without relying on string searches.

