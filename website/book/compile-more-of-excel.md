<!-- Generated from docs/book/book.xml. -->

# Toward a full Excel compiler

Try compiling a formula from a different workbook. Where does it fail? That answer tells you which part of an Excel-to-application compiler to build next. The current example handles one numeric worksheet and a small formula vocabulary. Real workbooks add more syntax, more kinds of values, and more ways for cells to depend on one another.

## Start with a second sheet

Move the annual rate to `Rates!B2` while keeping it at 5 percent. Rewrite the first interest formula as `ROUND(B11*Rates!$B$2/12,2)`. Independently recalculate it in Excel. On the original loan, `Loan!D11` should still produce $1,000.00. Now you have a small test that crosses the whole pipeline.

- Read every worksheet by following the workbook’s relationship IDs. Parse sheet-qualified references, including quoted sheet names and their escapes.
- Resolve reads and index cells by sheet plus address. Use those same keys for scheduling and cycle detection. A reference to `B2` on one sheet must stay distinct from `B2` on another.
- Update the emitter to preserve that identity. Diff the resolved read and generated assignment, then compare the result with Excel. Point the named input `AnnualRate` and the remaining formulas at the new rate cell and rerun the original loan cases.

## Grow syntax and semantics together

Use the [Excel file format specification](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-xlsx/) to build a corpus of stored formulas. Expand the grammar for names, tables and structured references, array formulas, unions and intersections, and operators with Excel’s precedence. Each grammar fixture should show the expected tree. Preserve the client-facing cell address in parser and resolver diagnostics.

Then make each supported formula mean what it means in Excel. Test blanks, text and number coercion, errors, dates, and functions whose behavior depends on whether the argument is a range or a scalar. Dynamic arrays need spill handling and dependency tracking. Volatile functions, circular models with iterative calculation, and links to other workbooks need explicit evaluation rules. Pick the Excel versions and workbook features you intend to support and report unsupported features with the affected cells.

Record an expected value, error, or spill range from the targeted version of Excel for each new feature. Compare intermediate values as well as the final output. Give an agent one failing workbook and ask it to fix the first stage that diverges. With those checks in place, worksheet support can grow independently of the browser, SVG, and MCP adapters that consume the compiled results.

