<!-- Generated from docs/book/book.xml. -->

# How the XML tools fit together

When you start another compiler, ask what you need to do to the data. Do you need to turn text into a tree, find something in a tree, check it, or build a new result? The loan compiler used a different tool for each job. The blocks below link to reference documentation and worked examples.

<div>
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 480 532" width="480" height="532" class="xml-technology-map" role="group" aria-labelledby="xml-map-title" aria-describedby="xml-map-desc" font-family="var(--font-sans, system-ui, sans-serif)" fill="var(--fg-1, #2A2622)" style="display:block;max-width:100%;height:auto;margin:1.25rem auto">
  <title id="xml-map-title">How the XML technologies fit together</title>
  <desc id="xml-map-desc">SpreadsheetML stores sheets as XML. iXML parses formula text into XML.
    XPath selects parts of a tree, XSD checks its shape, XQuery builds new trees, and XSLT applies templates.
    In this book XQuery draws SVG and XSLT emits TypeScript. Each block links to documentation or an example.</desc>
  <defs>
    <pattern id="xml-map-minor" width="8" height="8" patternUnits="userSpaceOnUse">
      <path d="M8 0H0V8" fill="none" stroke="var(--grid-minor, #ede4d6)"/>
    </pattern>
    <pattern id="xml-map-grid" width="40" height="40" patternUnits="userSpaceOnUse">
      <rect width="40" height="40" fill="url(#xml-map-minor)"/>
      <path d="M40 0H0V40" fill="none" stroke="var(--grid-major, #e7dac8)"/>
    </pattern>
    <marker id="xml-map-arrow" viewBox="0 0 8 8" refX="7" refY="4" markerWidth="7" markerHeight="7" orient="auto">
      <path d="m1 1 6 3-6 3" fill="none" stroke="var(--fg-2, #5C544B)"/>
    </marker>
    <g id="xml-map-register" fill="none" stroke="var(--fg-2, #5C544B)">
      <circle r="3"/>
      <path d="M-6 0H6M0-6V6"/>
    </g>
    <rect id="xml-map-block" width="192" height="64" fill="var(--bg-app, #F4EEE2)" stroke="var(--fg-2, #5C544B)" stroke-width="1.25"/>
  </defs>
  <rect x="1" y="1" width="478" height="530" fill="var(--surface-1, #FAF6EE)" stroke="var(--rule, #2A2622)" stroke-width="1.5"/>
  <rect x="6" y="6" width="468" height="520" fill="url(#xml-map-grid)" stroke="var(--border-1, #DACEB8)"/>
  <use href="#xml-map-register" x="17" y="17"/>
  <use href="#xml-map-register" x="463" y="17"/>
  <use href="#xml-map-register" x="17" y="515"/>
  <use href="#xml-map-register" x="463" y="515"/>
  <g fill="none" stroke="var(--fg-2, #5C544B)" stroke-width="1.5" marker-end="url(#xml-map-arrow)">
    <path d="M124 96V110L132 118H180V136"/>
    <path d="M356 96V110L348 118H300V136"/>
    <path d="M240 216L232 224H132L124 232V248"/>
    <path d="M240 216L248 224H348L356 232V248"/>
    <path d="M240 216V318L232 326H132L124 334V348"/>
    <path d="M240 318L248 326H348L356 334V348"/>
    <path d="M124 412V448"/>
    <path d="M356 412V448"/>
  </g>
  <g fill="var(--fg-2, #5C544B)">
    <path d="M121 93h6v6h-6zM353 93h6v6h-6zM237 197h6v6h-6zM121 409h6v6h-6zM353 409h6v6h-6z"/>
    <path d="M240 200V216" fill="none" stroke="var(--fg-2, #5C544B)" stroke-width="1.5"/>
    <circle cx="240" cy="216" r="2.5"/>
    <circle cx="240" cy="318" r="2.5"/>
  </g>
  <!-- HTML links expose the pathname that VitePress uses to prefetch pages. -->
  <g text-anchor="middle" font-size="17" fill="var(--fg-2, #5C544B)">
    <g>
      <use href="#xml-map-block" x="28" y="32"/>
      <text x="124" y="59" font-size="22" font-weight="600" fill="var(--fg-1, #2A2622)" text-decoration="underline">SpreadsheetML</text>
      <text x="124" y="82">Stores Excel sheets</text>
      <foreignObject x="28" y="32" width="192" height="64">
        <a xmlns="http://www.w3.org/1999/xhtml" class="xml-map-link" href="/book/open-the-workbook#how-spreadsheetml-works" aria-label="SpreadsheetML primer" style="display:block;width:100%;height:100%"> </a>
      </foreignObject>
    </g>
    <g>
      <use href="#xml-map-block" x="260" y="32"/>
      <text x="356" y="59" font-size="22" font-weight="600" fill="var(--fg-1, #2A2622)" text-decoration="underline">iXML</text>
      <text x="356" y="82">Parses text into trees</text>
      <foreignObject x="260" y="32" width="192" height="64">
        <a xmlns="http://www.w3.org/1999/xhtml" class="xml-map-link" href="/reference/fn/invisible-xml" aria-label="iXML function reference" style="display:block;width:100%;height:100%"> </a>
      </foreignObject>
    </g>
    <g>
      <rect x="120" y="136" width="240" height="64" fill="var(--accent-subtle, #D8E8DF)" stroke="var(--accent, #1F5E4A)" stroke-width="1.25"/>
      <text x="240" y="163" font-size="22" font-weight="600" fill="var(--fg-1, #2A2622)" text-decoration="underline">XML</text>
      <text x="240" y="186">Stores structured data</text>
      <foreignObject x="120" y="136" width="240" height="64">
        <a xmlns="http://www.w3.org/1999/xhtml" class="xml-map-link" href="/reference/fn/parse-xml" aria-label="XML parsing reference" style="display:block;width:100%;height:100%"> </a>
      </foreignObject>
    </g>
    <g>
      <use href="#xml-map-block" x="28" y="248"/>
      <text x="124" y="275" font-size="22" font-weight="600" fill="var(--fg-1, #2A2622)" text-decoration="underline">XPath</text>
      <text x="124" y="298">Selects and evaluates</text>
      <foreignObject x="28" y="248" width="192" height="64">
        <a xmlns="http://www.w3.org/1999/xhtml" class="xml-map-link" href="https://qt4cg.org/specifications/xquery-40/xpath-40.html" aria-label="XPath 4.0 language reference" style="display:block;width:100%;height:100%"> </a>
      </foreignObject>
    </g>
    <g>
      <use href="#xml-map-block" x="260" y="248"/>
      <text x="356" y="275" font-size="22" font-weight="600" fill="var(--fg-1, #2A2622)" text-decoration="underline">XSD</text>
      <text x="356" y="298">Checks shape and types</text>
      <foreignObject x="260" y="248" width="192" height="64">
        <a xmlns="http://www.w3.org/1999/xhtml" class="xml-map-link" href="/reference/fn/xsd-validator" aria-label="XSD validation reference" style="display:block;width:100%;height:100%"> </a>
      </foreignObject>
    </g>
    <g>
      <use href="#xml-map-block" x="28" y="348"/>
      <text x="124" y="375" font-size="22" font-weight="600" fill="var(--fg-1, #2A2622)" text-decoration="underline">XQuery</text>
      <text x="124" y="398">Builds new trees</text>
      <foreignObject x="28" y="348" width="192" height="64">
        <a xmlns="http://www.w3.org/1999/xhtml" class="xml-map-link" href="https://qt4cg.org/specifications/xquery-40/xquery-40.html" aria-label="XQuery 4.0 language reference" style="display:block;width:100%;height:100%"> </a>
      </foreignObject>
    </g>
    <g>
      <use href="#xml-map-block" x="260" y="348"/>
      <text x="356" y="375" font-size="22" font-weight="600" fill="var(--fg-1, #2A2622)" text-decoration="underline">XSLT</text>
      <text x="356" y="398">Applies templates</text>
      <foreignObject x="260" y="348" width="192" height="64">
        <a xmlns="http://www.w3.org/1999/xhtml" class="xml-map-link" href="/reference/fn/transform" aria-label="XSLT transformation reference" style="display:block;width:100%;height:100%"> </a>
      </foreignObject>
    </g>
    <g>
      <use href="#xml-map-block" x="28" y="448"/>
      <text x="124" y="475" font-size="22" font-weight="600" fill="var(--fg-1, #2A2622)" text-decoration="underline">SVG</text>
      <text x="124" y="498">Draws the chart</text>
      <foreignObject x="28" y="448" width="192" height="64">
        <a xmlns="http://www.w3.org/1999/xhtml" class="xml-map-link" href="/book/plot-the-payments" aria-label="SVG payment chart example" style="display:block;width:100%;height:100%"> </a>
      </foreignObject>
    </g>
    <g>
      <use href="#xml-map-block" x="260" y="448"/>
      <text x="356" y="475" font-size="22" font-weight="600" fill="var(--fg-1, #2A2622)" text-decoration="underline">TypeScript</text>
      <text x="356" y="498">Compiles to JavaScript</text>
      <foreignObject x="260" y="448" width="192" height="64">
        <a xmlns="http://www.w3.org/1999/xhtml" class="xml-map-link" href="/book/generate-typescript" aria-label="TypeScript generation example" style="display:block;width:100%;height:100%"> </a>
      </foreignObject>
    </g>
  </g>
</svg>
</div>

## Read, check, and transform a tree

- *XML is the data.* Elements and attributes give a document structure. SpreadsheetML supplies names such as `sheetData` and `c` for spreadsheet data. The compiler’s `program.xml` defines a smaller vocabulary for resolved formulas. [See a grid and its XML](/book/open-the-workbook#how-spreadsheetml-works).
- *iXML parses text.* A grammar says which strings it accepts and what XML tree each one produces. Here it turns `ROUND(B11*$B$3/12,2)` into a tree with a function call, operators, and references. [Run the formula parser](/book/formula-grammar).
- *XPath finds and computes things.* A path such as `//*:c[@r="D11"]/*:f` selects one cell’s formula. XPath expressions also compute values, and both XQuery and XSLT use them. [Try a worksheet query](/book/open-the-workbook#read-the-first-payment-row).
- *XSD checks the structure of a document.* It can require attributes, assign types, and check relationships between values. Here it checks that each input’s minimum is at most its maximum. [Try the schema check](/book/validate-the-interface).
- *XQuery can construct a result.* Use XPath to find the nodes, then use variables, loops, and XML constructors to assemble a new tree. The compiler uses XQuery to resolve references and put cells in evaluation order. The chart query builds an SVG document from the calculated balances. [Build a dependency report](/book/query-the-calculation).
- *XSLT transforms by matching templates.* A template handles each kind of node it matches and can call templates on the children. The workbook emitter matches reads, operators, and calls, then writes TypeScript as text. [Run the emitter](/book/generate-typescript#see-the-templates-write-typescript).

SVG is an XML vocabulary for drawing. TypeScript compiles to the JavaScript the calculator and MCP tool run. Both are outputs you can trace to the loan rules. The intermediate trees give you a place to check what each pass did.

