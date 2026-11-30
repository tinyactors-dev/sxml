<!-- Generated from docs/book/book.xml. -->

# Introduction

Someone has already written the program for paying down a loan. It’s an Excel spreadsheet they open every month. Cell `D11` computes one month’s interest. The next row starts with the balance the previous row left behind. Change the extra payment and those formulas tell you when the balance reaches zero.

Suppose you want that calculation on a web page. Later, you want an agent to compare payment schedules. You could have it rewrite the calculation for each use, then check every version whenever a formula changes. Here, the Excel file itself is the source program. Excel calls the file a workbook. You will build a compiler that reads it and generates the calculation both interfaces call.

## The compilation strategy

Keep the spreadsheet as the source for the loan rules. Use the interface XML to say which cells callers can change and which results they can see. The compiler resolves the formulas into an ordered tree, then turns that tree into one JavaScript calculation that three interfaces can share.

<div>
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 480 612" width="480" height="612"
     role="img" aria-labelledby="compiler-pipeline-title" aria-describedby="compiler-pipeline-desc"
     font-family="var(--font-sans, system-ui, sans-serif)" fill="var(--fg-1, #2A2622)"
     style="display:block;max-width:100%;height:auto;margin:1.25rem auto">
  <title id="compiler-pipeline-title">From Excel workbook to executable calculation</title>
  <desc id="compiler-pipeline-desc">The compiler opens the Excel workbook and uses XPath to select cells from the worksheet XML. iXML parses the formulas.
    XSD checks the interface XML. XQuery resolves cell references and orders the cells in program.xml.
    XSLT emits TypeScript, and tsc builds a JavaScript module. A test checks the computed cells against
    LibreOffice Calc. The browser app, MCP tool and SVG chart all use the generated module.</desc>
  <defs>
    <pattern id="compiler-grid-minor" width="8" height="8" patternUnits="userSpaceOnUse">
      <path d="M8 0H0V8" fill="none" stroke="var(--grid-minor, #ede4d6)" stroke-width="1"/>
    </pattern>
    <pattern id="compiler-grid" width="40" height="40" patternUnits="userSpaceOnUse">
      <rect width="40" height="40" fill="url(#compiler-grid-minor)"/>
      <path d="M40 0H0V40" fill="none" stroke="var(--grid-major, #e7dac8)" stroke-width="1"/>
    </pattern>
    <marker id="compiler-arrow" viewBox="0 0 8 8" refX="7" refY="4" markerWidth="7" markerHeight="7" orient="auto">
      <path d="m1 1 6 3-6 3" fill="none" stroke="var(--accent, #1F5E4A)" stroke-linecap="square"/>
    </marker>
    <marker id="compiler-side-arrow" viewBox="0 0 8 8" refX="7" refY="4" markerWidth="7" markerHeight="7" orient="auto">
      <path d="m1 1 6 3-6 3" fill="none" stroke="var(--fg-2, #5C544B)" stroke-linecap="square"/>
    </marker>
    <g id="compiler-registration" fill="none" stroke="var(--fg-2, #5C544B)" stroke-width="1">
      <circle r="3"/>
      <path d="M-6 0H6M0-6V6"/>
    </g>
  </defs>
  <rect x="1" y="1" width="478" height="610" fill="var(--surface-1, #FAF6EE)" stroke="var(--rule, #2A2622)" stroke-width="1.5"/>
  <rect x="6" y="6" width="468" height="600" fill="url(#compiler-grid)" stroke="var(--border-1, #DACEB8)"/>
  <use href="#compiler-registration" x="17" y="17"/>
  <use href="#compiler-registration" x="463" y="17"/>
  <use href="#compiler-registration" x="17" y="595"/>
  <use href="#compiler-registration" x="463" y="595"/>
  <!-- Traces follow the data. The pine spine is the path from workbook to module. -->
  <g fill="none" stroke="var(--accent, #1F5E4A)" stroke-width="1.75" marker-end="url(#compiler-arrow)">
    <path d="M148 104V130"/>
    <path d="M148 200V226"/>
    <path d="M148 296V322"/>
    <path d="M148 392V418"/>
  </g>
  <g fill="none" stroke="var(--fg-2, #5C544B)" stroke-width="1.5" marker-end="url(#compiler-side-arrow)">
    <path d="M306 208H288L280 216V253L272 261H258"/>
    <path d="M258 453H306"/>
    <path d="M148 488V513L140 521H104L96 529V548"/>
    <path d="M148 513L156 521H232L240 529V548"/>
    <path d="M232 521H376L384 529V548"/>
  </g>
  <g fill="var(--fg-2, #5C544B)">
    <circle cx="148" cy="513" r="2.5"/>
    <circle cx="232" cy="521" r="2.5"/>
  </g>
  <g fill="var(--bg-app, #F4EEE2)" stroke="var(--fg-2, #5C544B)" stroke-width="1.25">
    <rect x="38" y="34" width="220" height="70"/>
    <rect x="38" y="130" width="220" height="70"/>
    <rect x="38" y="226" width="220" height="70"/>
    <rect x="38" y="322" width="220" height="70"/>
    <rect x="306" y="173" width="136" height="70"/>
    <rect x="306" y="418" width="136" height="70"/>
    <rect x="32" y="548" width="128" height="40"/>
    <rect x="176" y="548" width="128" height="40"/>
    <rect x="320" y="548" width="128" height="40"/>
  </g>
  <rect x="38" y="418" width="220" height="70" fill="var(--accent-subtle, #D8E8DF)"
        stroke="var(--accent, #1F5E4A)" stroke-width="1.25"/>
  <g fill="var(--accent, #1F5E4A)">
    <path d="M145 101h6v6h-6zM145 197h6v6h-6zM145 293h6v6h-6zM145 389h6v6h-6z"/>
  </g>
  <g fill="var(--fg-2, #5C544B)">
    <path d="M303 205h6v6h-6zM255 450h6v6h-6zM145 485h6v6h-6z"/>
  </g>
  <g font-size="22" font-weight="600">
    <text x="54" y="64">Read the workbook</text>
    <text x="54" y="160">Parse formulas</text>
    <text x="54" y="256">Resolve and order</text>
    <text x="54" y="352">Emit TypeScript</text>
    <text x="54" y="448">Executable module</text>
  </g>
  <g font-size="15" font-family="var(--font-mono, monospace)" fill="var(--fg-2, #5C544B)">
    <text x="54" y="87">XPath · worksheet XML</text>
    <text x="54" y="183">iXML · formula trees</text>
    <text x="54" y="279">XQuery · program.xml</text>
    <text x="54" y="375">XSLT · compiled.ts</text>
    <text x="54" y="471">tsc · compiled.js</text>
  </g>
  <g font-size="19" font-weight="600" text-anchor="middle">
    <text x="374" y="201">Interface XML</text>
    <text x="374" y="446">Check results</text>
    <text x="96" y="574">Browser app</text>
    <text x="240" y="574">MCP tool</text>
    <text x="384" y="574">SVG chart</text>
  </g>
  <g font-size="16" text-anchor="middle" fill="var(--fg-2, #5C544B)">
    <text x="374" y="223">Validate with XSD</text>
    <text x="374" y="468">LibreOffice Calc</text>
  </g>
</svg>
</div>

Each pass leaves something you can inspect. The [worksheet XML](/book/open-the-workbook) shows the saved formula. The [resolved tree](/book/resolve-references) shows the addresses it reads and which cells must run first. The [generated TypeScript](/book/generate-typescript) shows what will execute. The [comparison with LibreOffice](/book/verify-results) tells you whether the compiled calculation agrees with the spreadsheet.

## From SpreadsheetML to TypeScript

The compiler supports a numeric worksheet and a small formula vocabulary. Use this map to trace the constructs the loan workbook uses. The [Excel compiler roadmap](/book/compile-more-of-excel) covers additional worksheet features.

| In the workbook | In the compiler and generated TypeScript |
| --- | --- |
| Sheet name and relationship ID | The compiler follows the relationship to find the worksheet XML. The worksheet becomes one ordered calculation in `evaluateCells`. |
| Cell address, such as `<c r="B11">` | The address becomes a key in `cells`. The cell’s value can be inspected as `cells["B11"]`. |
| Numeric value `<v>` | A cell with a literal number initializes its slot. When `<f>` and `<v>` appear together, the compiler takes the formula as the source and recalculates the value. |
| Formula `<f>`, including shared formulas | iXML parses the expression. The resolver expands shared formulas to each cell’s address. The optimized emitter writes a function for each distinct formula body and calls it when the cell is due. |
| Fixed and relative references, such as `$B$3` and `B11` | XQuery resolves each read to a cell address. The emitter can keep the literal key `cells["B3"]` and represent a moving read as `cells["B" + row]` in a shared function. |
| Operators and formula calls | Arithmetic becomes TypeScript expressions. `ROUND` calls the runtime’s `round` helper. `IF` becomes a conditional expression, which evaluates the branch it selects. |
| Range such as `C11:C370` | The resolver lists the reads in spreadsheet order. The emitter builds an array and can use its bounds when the addresses form a consecutive run in one column. |
| Repeated worksheet rows | Consecutive rows with the same ordered assignments can share one loop. Each iteration calls the formula functions for its own row and stores the results. |
| Named ranges and the interface XML | XSD validates the interface. The compiler resolves each named range to its cell. Exposed inputs become validated arguments and exposed outputs become keys in `summary`. |

Use the [straight-line translation](/book/generate-typescript) to follow one formula at a time. Then [run the optimized emitter](/book/fold-the-rows) to see function sharing and the row loop over the same resolved tree.

## Why build a compiler?

A compiler pays off when the same translation comes up again. A formula changes, you rebuild, and both interfaces get the new calculation. The compiler makes decisions you can review. Which cells can a user change? Which cells must be calculated first? What happens when the workbook uses a formula the compiler cannot translate?

Agents can write a grammar, add a compiler pass, and fix a failing test. Your job is to give them a precise change and an example that can prove the result wrong. If a payment differs from the spreadsheet, find the first cell where the two calculations disagree. Inspect that cell’s formula, the tree the compiler made from it, and the code it generated. Each is small enough to review on its own.

## Why XML?

An Excel workbook already stores its worksheets as XML inside a ZIP file. The formula inside each cell is text, and Invisible XML gives us a way to turn that text into another tree. XPath selects what we need, XQuery constructs a tree with the references resolved, and XSLT walks that tree to emit TypeScript.

This is the functional programming idea the book is about. Give a pass a tree. Let it select, combine, or construct values. Inspect the result before running the next pass. In XSLT, the program itself is written in XML, with a template for each kind of expression it knows how to emit. The same approach works on other sources when you can give them a tree shape.

## How to read this book

Start with [the working example](/book/run-the-workbook). Part I opens the workbook and parses formulas with iXML. Part II uses XQuery to build and inspect the calculation, emits TypeScript, and folds repeated rows into a loop. Part III validates the interface with XSD and runs the calculation in a browser, an SVG chart, and a local Model Context Protocol (MCP) tool.

The book’s editable XML exercises, source listings, and calculator all run in the browser. Terminal recipes are available if you want to rebuild the full project locally. The checked-in comparison values come from LibreOffice Calc.

