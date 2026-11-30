<!-- Generated from docs/book/book.xml. -->

# Build a calculation you can inspect

The previous chapter turned a worksheet into a sequence of cells whose dependencies appear before their readers. Now we can emit each assignment in that order. XSLT templates determine how each expression in the XML becomes text in the generated TypeScript.

## Emit one read at a time

Look at the template for a `read` in [`emit.xsl`](/book/listings?file=emit.xsl). It takes the address from the tree and quotes it as a JavaScript string. For `<read cell="B11"/>` it produces `cells["B11"]`.

```xml
<xsl:template match="read">
  <xsl:value-of select="'cells[' || f:json(string(@cell)) || ']'"/>
</xsl:template>
```

The template for a binary operator asks the stylesheet to render each child and puts the operator between them. It adds parentheses to preserve the grouping from the tree. The `ROUND` call renders its two arguments and calls the runtime’s `round` function. These templates compose to produce the entire line for `D11`.

```sh
sxml transform --output=build/compiled.ts --force emit.xsl build/program.xml
grep -F 'cells["D11"] =' build/compiled.ts
```

```typescript
  cells["D11"] = round(((cells["B11"] * cells["B3"]) / 12), 2)
```

The cell now has one assignment. When that line executes, the cells it reads already have values.

## Preserve the meaning of a branch

Find `D2` in the generated [`compiled.ts`](/book/listings?file=base%2Fcompiled.ts). Its formula chooses how to calculate the scheduled payment when the rate is zero. The `IF` template emits a conditional expression. It renders all three child expressions into the source code, and JavaScript evaluates the condition and the chosen branch at runtime.

```sh
grep -F 'cells["D2"] =' build/compiled.ts
```

The schedule orders the references used by the cell. The conditional controls which arithmetic this assignment performs. This is one place where emitting a generic function call would matter. JavaScript evaluates arguments before invoking an ordinary function.

## Run the generated module

[`compile.sh`](/book/listings?file=compile.sh) already translated the TypeScript and its runtime into JavaScript. After changing the stylesheet, rerun the build so the JavaScript includes your changes. Use `evaluateCells` to inspect intermediate values.

```sh
./compile.sh loan.xlsx interface-base.xml build
node --input-type=module <<'JS'
import { evaluateCells } from './build/compiled.js'
const cells = evaluateCells()
console.log(cells.D11, cells.E11, cells.B12)
JS
```

```text
1000 239511.63 239511.63
```

The first interest charge is 1,000. The closing balance in `E11` becomes the opening balance in `B12`. The browser and agent tool call the same module through `calculate`, which collects the summary and the schedule through payoff from the computed cells.

TypeScript can check the generated code’s types. To see whether it computes the right values, [compare it against the workbook](/book/verify-results).

