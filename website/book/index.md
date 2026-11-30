<!-- Generated from docs/book/book.xml. -->

# The Workbook Is the Program

Build a compiler that turns an Excel workbook into a web app and a tool an agent can call.

The workbook already contains the program. Its formulas say how to compute a payment, accumulate interest, and decide when the balance reaches zero. We will read those formulas, make their dependencies explicit, and generate code that runs in a browser or behind a tool call.

[Try the generated app](/book/assets/calculator.html) · [Download the workbook](/book/assets/loan.xlsx) · [Download the compiler and examples](/book/assets/workbook-compiler.tar.gz)

Each chapter follows a value you can see in the workbook. An agent can help write a compiler pass. You can check its work from the tree the pass produces and the values the generated program computes.

## Read the program

- [Run the workbook three ways](/book/run-the-workbook)
- [Open the workbook](/book/open-the-workbook)
- [Give formulas a grammar](/book/formula-grammar)

## Compile the calculation

- [Make every reference explicit](/book/resolve-references)
- [Build a calculation you can inspect](/book/generate-typescript)
- [Check the results against the workbook](/book/verify-results)

## Run the program somewhere else

- [Build the web app](/book/web-app)
- [Give an agent the same calculation](/book/agent-tool)
- [Change the workbook with an agent](/book/change-the-workbook)

