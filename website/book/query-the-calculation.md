<!-- Generated from docs/book/book.xml. -->

# Interrogate the compiler with XQuery

Someone asks why the first payment changed. Start with the data the compiler already has. In [`program.xml`](/book/listings?file=base%2Fprogram.xml), every read points to a concrete cell, and cells are listed in evaluation order. You can build an inspection report with the same language that compiled the formulas.

## Make a report from the resolved tree

```xquery
<review>{
  for $cell in /program/cells/cell[@id = ("C11", "D11", "E11")]
  return <step cell="{$cell/@id}"
               reads="{string-join(distinct-values($cell//read/@cell), " ")}"/>
}</review>
```

<BookExercise :config="{&quot;engine&quot;:&quot;xquery&quot;,&quot;program&quot;:&quot;&lt;review>{\n  for $cell in \/program\/cells\/cell[@id = (\&quot;C11\&quot;, \&quot;D11\&quot;, \&quot;E11\&quot;)]\n  return &lt;step cell=\&quot;{$cell\/@id}\&quot;\n               reads=\&quot;{string-join(distinct-values($cell\/\/read\/@cell), \&quot; \&quot;)}\&quot;\/>\n}&lt;\/review>&quot;,&quot;source&quot;:&quot;base\/program.xml&quot;,&quot;method&quot;:&quot;xml&quot;}" />

::: details Run in a terminal

```sh
sxml xquery --context-item=base/program.xml --method=xml --expression='
<review>{
  for $cell in /program/cells/cell[@id = ("C11", "D11", "E11")]
  return <step cell="{$cell/@id}"
               reads="{string-join(distinct-values($cell//read/@cell), " ")}"/>
}</review>'
```

:::

```xml
<review>
  <step cell="D11" reads="B11 B3"/>
  <step cell="C11" reads="B11 A11 B4 D11 D2 B5"/>
  <step cell="E11" reads="B11 D11 C11"/>
</review>
```

The report preserves evaluation order. `D11` computes interest before `C11` computes the payment. `E11` reads both to produce the closing balance. Inside each constructed element, the braces run an expression and put the result into the new tree. The original XML stays available for the next query.

## Index the tree and ask another question

Now ask which declared inputs each of the first two interest cells reads directly. Build a map keyed by address and look up each requested cell by calling the map as a function. The predicate keeps only reads of declared inputs.

```xquery
let $cells := map:merge(/program/cells/cell ! map:entry(string(@id), .))
let $inputs := /program/interface/input/@cell ! string()
return string-join(
  for $id in ("D11", "D12")
  let $changed := $cells($id)//read/@cell[. = $inputs]
  return $id || ": " || string-join(distinct-values($changed), " "),
  codepoints-to-string(10))
```

<BookExercise :config="{&quot;engine&quot;:&quot;xquery&quot;,&quot;program&quot;:&quot;let $cells := map:merge(\/program\/cells\/cell ! map:entry(string(@id), .))\nlet $inputs := \/program\/interface\/input\/@cell ! string()\nreturn string-join(\n  for $id in (\&quot;D11\&quot;, \&quot;D12\&quot;)\n  let $changed := $cells($id)\/\/read\/@cell[. = $inputs]\n  return $id || \&quot;: \&quot; || string-join(distinct-values($changed), \&quot; \&quot;),\n  codepoints-to-string(10))&quot;,&quot;source&quot;:&quot;base\/program.xml&quot;,&quot;method&quot;:&quot;text&quot;}" />

::: details Run in a terminal

```sh
sxml xquery --context-item=base/program.xml --method=text --expression='
let $cells := map:merge(/program/cells/cell ! map:entry(string(@id), .))
let $inputs := /program/interface/input/@cell ! string()
return string-join(
  for $id in ("D11", "D12")
  let $changed := $cells($id)//read/@cell[. = $inputs]
  return $id || ": " || string-join(distinct-values($changed), " "),
  codepoints-to-string(10))'
```

:::

```text
D11: B3
D12: B3
```

Both read the rate directly. Earlier balances carry the effect of other inputs, so a full impact report would also follow reads of calculated cells. The compiler does that traversal in [`compile.xq`](/book/listings?file=compile.xq). It folds over dependencies with an accumulated order and a map of cells already visited. XPath finds the edges, maps make addresses lookup keys, and XQuery functions carry state through the traversal.

