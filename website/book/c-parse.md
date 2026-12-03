<!-- Generated from docs/book/book.xml. -->

# Parse C into a tree

Find the return expression before you think about native code. iXML names the grammar rules that should appear in the tree. The multiplicative rule is nested in the additive rule, so each pass after parsing sees the intended precedence.

## Make precedence visible

Start with this small arithmetic grammar. The first rule, `sum`, is the entry point. A minus before quoted punctuation keeps the character out of the resulting tree. The element nesting still tells you which operation binds first.

```xquery
let $grammar := "
sum: product, (-'+', product)*.
product: integer, (-'*', integer)*.
integer: ['0'-'9']+.
"
return invisible-xml($grammar)("3+4*5")
```

<BookExercise :config="{&quot;engine&quot;:&quot;xquery&quot;,&quot;program&quot;:&quot;let $grammar := \&quot;\nsum: product, (-'+', product)*.\nproduct: integer, (-'*', integer)*.\ninteger: ['0'-'9']+.\n\&quot;\nreturn invisible-xml($grammar)(\&quot;3+4*5\&quot;)&quot;,&quot;method&quot;:&quot;xml&quot;}" />

The sum contains two products. The second product contains 4 and 5. Try swapping the operators and predict how the nesting changes. The full C grammar also recognizes unary operators, casts, parentheses, and the rest of the expression hierarchy.

## Inspect the parser’s output

```xpath
/translation-unit/function/block/return
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;\/translation-unit\/function\/block\/return&quot;,&quot;source&quot;:&quot;c-lab\/syntax.xml&quot;,&quot;method&quot;:&quot;xml&quot;}" />

::: details Run in a terminal

```sh
# Run from the repository root on x86-64 Linux.
root=$PWD
clang -E -P "$root/docs/book/c-lab/example.c" -o /tmp/sxml-c-example.i
cd "$root/spikes/c-bootstrap"
sxml xquery --method=xml --param=source=/tmp/sxml-c-example.i \
  --output=/tmp/sxml-c-syntax.xml parse.xq
```

:::

Try `/translation-unit/typedef` in the query. The tree distinguishes the spelling `score` from its built-in type `int`. Later, the lowering pass will connect those two nodes.

## Know when punctuation is ambiguous

`T * p;` can declare a pointer when `T` names a type, or multiply two values when it names an object. The prototype marks keywords before parsing and can retry an ambiguous parse with unshadowed typedef names marked as types. It rejects a remaining ambiguity. A more general front end must track the ordinary identifier namespace, scope entry, and shadowing as declarations become visible.

Use a pair of fixtures when extending a grammar. Declare `T` as a typedef in one fixture and shadow it with an object in a nested scope in the other. Compare the intended trees and diagnostics. See [the parser driver](https://github.com/tinyactors-dev/sxml/blob/main/spikes/c-bootstrap/parse.xqm) and [the grammar](https://github.com/tinyactors-dev/sxml/blob/main/spikes/c-bootstrap/c.ixml). Next, [give the syntax a type and an evaluation order](/book/c-lower).

