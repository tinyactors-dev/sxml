<!-- Generated from docs/book/book.xml. -->

# Build a calculation you can inspect

The XML program lists resolved cells in the order they should run. Each cell contains a number, a read, an operator, or a call. One XSLT template handles each kind of expression and returns the text for that part of the program.

## Follow a single cell

```sh
sxml transform --output=build/compiled.ts --force emit.xsl build/program.xml
rg -F 'cells["D11"] =' build/compiled.ts
```

The template for a cell read emits a lookup into `cells`. The template for a binary operator renders its two child expressions and encloses them in parentheses. The template for `IF` emits a conditional expression, so JavaScript evaluates only the selected branch.

The TypeScript build checks the result. The emitted calculation also depends on a small runtime for spreadsheet behavior such as rounding and `PMT`. That runtime is shared by the browser and the MCP server.

```sh
node --input-type=module -e 'import {calculate} from "./build/compiled.js"; console.log(calculate().summary)'
```

Change a single formula and look at `program.xml` before debugging generated text. If the resolved cell is correct there, the emitter or runtime is the next place to look.

