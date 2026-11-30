<!-- Generated from docs/book/book.xml. -->

# Introduction

Someone has already written the program for paying down a loan. It’s an Excel spreadsheet they open every month. Cell `D11` computes one month’s interest. The next row starts with the balance the previous row left behind. Change the extra payment and those formulas tell you when the balance reaches zero.

Suppose you want that calculation on a web page. Later, you want an agent to compare payment schedules. You could have it rewrite the calculation for each use, then check every version whenever a formula changes. Here, the Excel file itself is the source program. Excel calls the file a workbook. You will build a compiler that reads it and generates the calculation both interfaces call.

## Why build a compiler?

A compiler pays off when the same translation comes up again. A formula changes, you rebuild, and both interfaces get the new calculation. The compiler makes decisions you can review. Which cells can a user change? Which cells must be calculated first? What happens when the workbook uses a formula the compiler cannot translate?

Agents can write a grammar, add a compiler pass, and fix a failing test. Your job is to give them a precise change and an example that can prove the result wrong. If a payment differs from the spreadsheet, find the first cell where the two calculations disagree. Inspect that cell’s formula, the tree the compiler made from it, and the code it generated. Each is small enough to review on its own.

## Why XML?

An Excel workbook already stores its worksheets as XML inside a ZIP file. The formula inside each cell is text, and Invisible XML gives us a way to turn that text into another tree. XPath selects what we need, XQuery constructs a tree with the references resolved, and XSLT walks that tree to emit TypeScript.

This is the functional programming idea the book is about. Give a pass a tree. Let it select, combine, or construct values. Inspect the result before running the next pass. In XSLT, the program itself is written in XML, with a template for each kind of expression it knows how to emit. The same approach works on other sources when you can give them a tree shape.

## How to read this book

Start with [the working example](/book/run-the-workbook). Part I opens the workbook and parses formulas with iXML. Part II uses XQuery to build and inspect the calculation, then checks it against the spreadsheet. Part III validates the interface with XSD and runs the calculation in a browser, an SVG chart, and a local Model Context Protocol (MCP) tool.

You can follow along with a terminal and a spreadsheet. The compiler handles the formulas used by these workbooks. The checked-in comparison values come from LibreOffice Calc. When you extend the example, the workbook gives you a place to get a new expected answer.

