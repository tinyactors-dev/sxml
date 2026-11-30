<!-- Generated from docs/book/book.xml. -->

# Open the workbook

Click cell `D2` in the spreadsheet. Its formula is visible in the formula bar. The compiler reads the same formula from a ZIP member inside the workbook.

```sh
unzip -p loan.xlsx xl/worksheets/sheet1.xml > sheet.xml
sxml xpath --context-item=sheet.xml '//*:c[@r="D2"]/*:f/string()'
```

```text
"IF(B3=0,ROUND(B2/B4,2),ROUND(-PMT(B3/12,B4,B2),2))"
```

A worksheet cell has an address in `r`. A formula is a child named `f`. A numeric input has a child named `v`. A spreadsheet can also store its last calculated answer in `v` beside a formula. The compiler takes the formula as the program. The verifier uses recalculated values as expected results.

## Find the inputs

```sh
unzip -p loan.xlsx xl/workbook.xml > workbook.xml
sxml xpath --context-item=workbook.xml   '//*:definedName ! concat(@name," = ",string(.))'
```

The name `MonthlyExtra` points to `Loan!$B$5`. The interface names that field and sets its label and input bounds. Most other cells stay internal, even though they are necessary to calculate the result.

The package links its sheet to a worksheet part through a relationship. This compiler checks that the input has a single sheet named `Loan` and that its relationship points to the supported part.

