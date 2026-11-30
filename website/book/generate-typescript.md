<!-- Generated from docs/book/book.xml. -->

# Build a calculation you can inspect

The compiler has a tree for each formula and an order for evaluating the cells. The XSLT stylesheet turns those trees into TypeScript. Follow one formula all the way through to see how the translation works.

## Follow D11 from the worksheet to the tree

Start with the first interest charge. In SpreadsheetML, this cell contains the following formula.

```xml
<m:c r="D11"><m:f>ROUND(B11*$B$3/12,2)</m:f></m:c>
```

The iXML parser finds the pieces of the formula. The XQuery pass fixes the grouping and resolves references into addresses. Run the XPath below to see the tree the stylesheet receives.

```xpath
//cell[@id="D11"]
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;\/\/cell[@id=\&quot;D11\&quot;]&quot;,&quot;source&quot;:&quot;base\/program.xml&quot;,&quot;method&quot;:&quot;xml&quot;}" />

::: details Run in a terminal

```sh
sxml xpath --context-item=base/program.xml --method=xml '//cell[@id="D11"]'
```

:::

```xml
<cell id="D11" formula="true">
  <call name="ROUND">
    <binary op="/">
      <binary op="*">
        <read cell="B11"/>
        <read cell="B3"/>
      </binary>
      <number>12</number>
    </binary>
    <number>2</number>
  </call>
</cell>
```

Read the tree from the inside out. The multiplication sits inside the division, and the division is the first argument to `ROUND`. By this stage `$B$3` has become a concrete read of `B3`. The emitter can work with this tree without parsing the formula again.

## See the templates write TypeScript

In [`emit.xsl`](/book/listings?file=emit.xsl), the template’s `match` pattern tells XSLT which kind of node it handles. For a `read`, `f:cell` writes a lookup into `cells`. In straight-line mode `$row` is empty, so the lookup uses the literal address and `f:json` supplies its quotes. The number rule writes the digits directly for the literals in `D11`.

```xsl
<xsl:template match="read">
  <xsl:param name="row" as="xs:integer?" tunnel="yes" select="()"/>
  <xsl:value-of select="f:cell(@cell, $row)"/>
</xsl:template>
```

For a `binary`, the rule writes an opening parenthesis, renders the first child, writes the operator, renders the second child, and closes the parenthesis. Each `apply-templates` finds the matching rule for that child.

```xsl
<xsl:template match="binary">
  <xsl:text>(</xsl:text><xsl:apply-templates select="*[1]"/>
  <xsl:value-of select="' ' || (if (@op = '=') then '===' else if (@op = '&lt;>') then '!==' else string(@op)) || ' '"/>
  <xsl:apply-templates select="*[2]"/><xsl:text>)</xsl:text>
</xsl:template>
```

This renders the inner multiplication as `(cells["B11"] * cells["B3"])`. The outer division uses the same rule and places that completed expression to the left of `/ 12`. Finally the call rule lowercases `ROUND` to `round` and emits its children separated by commas.

```xsl
<xsl:template match="call">
  <xsl:variable name="name" select="lower-case(@name)"/>
  <xsl:value-of select="(if ($name = ('min', 'max')) then 'Math.' else '') || $name || '('"/>
  <xsl:for-each select="*">
    <xsl:if test="position() gt 1"><xsl:text>, </xsl:text></xsl:if>
    <xsl:apply-templates select="."/>
  </xsl:for-each>
  <xsl:text>)</xsl:text>
</xsl:template>
```

The loop over `cells/cell` writes the assignment prefix `cells["D11"] = ` from the cell’s `id`, then applies these templates to its expression child. Run the emitter in straight-line mode on the supplied tree and find that line in its output.

<BookExercise :config="{&quot;engine&quot;:&quot;xslt&quot;,&quot;program&quot;:&quot;&quot;,&quot;source&quot;:&quot;base\/program.xml&quot;,&quot;file&quot;:&quot;emit.xsl&quot;,&quot;variables&quot;:{&quot;optimize&quot;:&quot;no&quot;}}" />

::: details Run in a terminal

```sh
sxml transform --param=optimize=no --output=translated.ts --force emit.xsl base/program.xml
grep -F 'cells["D11"] =' translated.ts
```

:::

```typescript
  cells["D11"] = round(((cells["B11"] * cells["B3"]) / 12), 2)
```

The stylesheet produced source text. The separate `tsc` step in [`compile.sh`](/book/listings?file=compile.sh) translates that TypeScript to JavaScript. When the resulting function runs, `B11` and `B3` already have values because the compiler scheduled them earlier.

## Preserve the meaning of a branch

Find `D2` in the generated [`compiled.ts`](/book/listings?file=base%2Fcompiled.ts). Its formula chooses how to calculate the scheduled payment when the rate is zero. The `IF` template emits a conditional expression. It renders all three child expressions into the source code, and JavaScript evaluates the condition and the chosen branch at runtime.

::: details Run in a terminal

```sh
grep -F 'cells["D2"] =' translated.ts
```

:::

The schedule orders the references used by the cell. The conditional controls which arithmetic this assignment performs. This is one place where emitting a generic function call would matter. JavaScript evaluates arguments before invoking an ordinary function.

## Run the generated module

[`compile.sh`](/book/listings?file=compile.sh) already translated the TypeScript and its runtime into JavaScript. After changing the stylesheet, rerun the build so the JavaScript includes your changes. Use `evaluateCells` to inspect intermediate values.

::: details Run in a terminal

```sh
./compile.sh loan.xlsx interface-base.xml build
node --input-type=module <<'JS'
import { evaluateCells } from './build/compiled.js'
const cells = evaluateCells()
console.log(cells.D11, cells.E11, cells.B12)
JS
```

:::

```text
1000 239511.63 239511.63
```

The first interest charge is 1,000. The closing balance in `E11` becomes the opening balance in `B12`. The browser and agent tool call the same module through `calculate`, which collects the summary and the schedule through payoff from the computed cells.

TypeScript can check the generated code’s types. Before checking its results against the spreadsheet, see how to [replace the repeated assignments with a loop](/book/fold-the-rows).

