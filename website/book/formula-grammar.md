<!-- Generated from docs/book/book.xml. -->

# Give formulas a grammar

The text `B11*$B$3/12` computes one month’s interest. A grammar gives the compiler a tree that identifies the references and the two operators. It also groups a multiplication before an addition when it parses a formula such as `B11+D11*2`.

```text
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

## Try one formula

In the extracted example directory, run this query. The grammar starts at `formula`. Rules marked with a leading minus contribute their contents without creating their own element.

```sh
sxml xpath --method=xml   'invisible-xml(unparsed-text("formula.ixml"))("B11*$B$3/12")'
```

Read the `product` node as an alternating list of operands and operators. The compiler folds the list from the left, so the result represents `(B11*$B$3)/12`. Parentheses need no separate node because the nested comparison already carries their grouping.

Give an agent formulas taken from the actual sheet and an expected tree for each new construct. Ask it to change the grammar while keeping the older trees stable. A spelling such as `XMATCH` may parse as a call. The next pass decides whether the compiler understands that call.

