<!-- Generated from docs/book/book.xml. -->

# Give formulas a grammar

The worksheet gives us `ROUND(B11*$B$3/12,2)` as text. To compile it, we need to know where a function argument ends, which names are cell references, and which operation happens first. Invisible XML (iXML) describes both the text we accept and the XML tree we get back.

## Start with one addition

This grammar accepts an uppercase cell address followed by a plus sign and a nonnegative integer. Run the expression below to apply it to `B11+2`, then change the input formula.

```ixml
expression: reference, -"+", number.
reference: ["A"-"Z"]+, ["1"-"9"], ["0"-"9"]*.
number: ["0"-"9"]+.
```

[Open `tiny.ixml` in Source listings](/book/listings?file=tiny.ixml)

```xpath
invisible-xml(unparsed-text("tiny.ixml"))("B11+2")
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;invisible-xml(unparsed-text(\&quot;tiny.ixml\&quot;))(\&quot;B11+2\&quot;)&quot;,&quot;method&quot;:&quot;xml&quot;,&quot;resources&quot;:[&quot;tiny.ixml&quot;]}" />

::: details Run in a terminal

```sh
sxml xpath --method=xml 'invisible-xml(unparsed-text("tiny.ixml"))("B11+2")'
```

:::

```xml
<expression><reference>B11</reference><number>2</number></expression>
```

The first rule sets the root. Commas put the pieces in order. A plus after a character set means one or more characters from that set, and an asterisk means zero or more. The minus before `"+"` consumes the literal plus sign without adding it to the output. Addition is the only operation this tiny grammar can express, so its tree does not need to name an operator.

## Keep the operators that have meaning

The workbook grammar accepts both addition and subtraction. It keeps their signs in an `add` node. It also has separate rules for `sum` and `product`. A sum takes products as operands, so multiplication groups more tightly than addition. Run this example using the included grammar.

```xpath
invisible-xml(unparsed-text("formula.ixml"))("B11+D11*2")
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;invisible-xml(unparsed-text(\&quot;formula.ixml\&quot;))(\&quot;B11+D11*2\&quot;)&quot;,&quot;method&quot;:&quot;xml&quot;,&quot;resources&quot;:[&quot;formula.ixml&quot;]}" />

::: details Run in a terminal

```sh
sxml xpath --method=xml 'invisible-xml(unparsed-text("formula.ixml"))("B11+D11*2")'
```

:::

Here is the `sum` subtree, formatted to show the grouping.

```xml
<sum>
  <product><unary><reference>B11</reference></unary></product>
  <add>+</add>
  <product>
    <unary><reference>D11</reference></unary>
    <multiply>*</multiply>
    <unary><number>2</number></unary>
  </product>
</sum>
```

Now try `B11*$B$3/12`. You get one product with three operands and two operators. The next pass folds those operations from the left, producing `(B11*$B$3)/12`. The parse tree keeps the dollar signs in the reference. The resolver will need them when it works out which cell a copied formula reads.

## Try input the compiler should reject

```xpath
invisible-xml(unparsed-text("formula.ixml"))("B11*")
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;invisible-xml(unparsed-text(\&quot;formula.ixml\&quot;))(\&quot;B11*\&quot;)&quot;,&quot;method&quot;:&quot;xml&quot;,&quot;resources&quot;:[&quot;formula.ixml&quot;]}" />

::: details Run in a terminal

```sh
sxml xpath --method=xml 'invisible-xml(unparsed-text("formula.ixml"))("B11*")'
```

:::

The parser returns a `failed` element. Its column is 5, the end of the input, where it expected another operand. A valid call such as `XMATCH(B11,B11:B12)` can get through the grammar. It then fails in the compiler’s next pass because the workbook compiler has no rule for that function. This is the distinction you want in a diagnostic. One formula is unfinished, and the other asks for a capability the compiler has yet to implement.

## Run the parser on cells in the workbook

`invisible-xml` compiles the grammar into a function. Call it over and over with the formulas you read from the worksheet. This query uses the packaged [`worksheet XML`](/book/listings?file=xl%2Fworksheets%2Fsheet1.xml), keeps the original cell address, and pulls the function name and references out of the parsed tree.

```xquery
declare namespace m="http://schemas.openxmlformats.org/spreadsheetml/2006/main";
let $parse := invisible-xml(unparsed-text("formula.ixml"))
for $cell in //m:c[@r = ("D11", "D12")]
let $tree := $parse(string($cell/m:f))
return <formula cell="{$cell/@r}">
  {$tree//call/@name, $tree//reference}
</formula>
```

<BookExercise :config="{&quot;engine&quot;:&quot;xquery&quot;,&quot;program&quot;:&quot;declare namespace m=\&quot;http:\/\/schemas.openxmlformats.org\/spreadsheetml\/2006\/main\&quot;;\nlet $parse := invisible-xml(unparsed-text(\&quot;formula.ixml\&quot;))\nfor $cell in \/\/m:c[@r = (\&quot;D11\&quot;, \&quot;D12\&quot;)]\nlet $tree := $parse(string($cell\/m:f))\nreturn &lt;formula cell=\&quot;{$cell\/@r}\&quot;>\n  {$tree\/\/call\/@name, $tree\/\/reference}\n&lt;\/formula>&quot;,&quot;source&quot;:&quot;xl\/worksheets\/sheet1.xml&quot;,&quot;method&quot;:&quot;xml&quot;,&quot;resources&quot;:[&quot;formula.ixml&quot;]}" />

::: details Run in a terminal

```sh
sxml xquery --context-item=xl/worksheets/sheet1.xml --method=xml --expression='
declare namespace m="http://schemas.openxmlformats.org/spreadsheetml/2006/main";
let $parse := invisible-xml(unparsed-text("formula.ixml"))
for $cell in //m:c[@r = ("D11", "D12")]
let $tree := $parse(string($cell/m:f))
return <formula cell="{$cell/@r}">
  {$tree//call/@name, $tree//reference}
</formula>'
```

:::

```xml
<formula cell="D11" name="ROUND"><reference>B11</reference><reference>$B$3</reference></formula>
<formula cell="D12" name="ROUND"><reference>B12</reference><reference>$B$3</reference></formula>
```

Both formulas pin the rate to `$B$3`. The balance reference changes from `B11` to `B12`. The query finds both patterns by following the same element names in each parse tree. If you want to see how the grammar shapes the XML, look for `@name` in the `call` rule. The `@` tells iXML to write the matched name as an attribute.

## Read the workbook grammar

```ixml
formula: space, comparison, space.
comparison: sum, (space, compare, space, sum)?.
sum: product, (space, add, space, product)*.
product: unary, (space, multiply, space, unary)*.
unary: (sign, space)*, atom.
-atom: call; range; reference; number; string; -"(", space, comparison, space, -")".
call: @name, space, -"(", space, (comparison ++ separator)?, space, -")".
range: reference, space, -":", space, reference.
reference: "$"?, ["A"-"Z"]+, "$"?, ["1"-"9"], ["0"-"9"]*.
number: ["0"-"9"]+, (".", ["0"-"9"]+)?.
string: -'"', ~['"']*, -'"'.
-name: ["A"-"Z"]+.
compare: ">="; "<="; "<>"; "="; "<"; ">".
add: "+"; "-".
multiply: "*"; "/".
sign: "+"; "-".
-separator: space, -",", space.
-space: -" "*.
```

[Open `formula.ixml` in Source listings](/book/listings?file=formula.ixml)

When you ask an agent to extend this grammar, give it a formula from the sheet and the tree you expect. Include an unfinished formula and an older case whose tree must still match. Those examples make the change reviewable even if the agent writes every rule.

Part II starts by [resolving the cell references](/book/resolve-references). The parser knows where they are. The next pass determines which cells they read and which one must run first.

