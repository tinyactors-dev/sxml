<!-- Generated from docs/book/book.xml. -->

# Resolve types and lower to XML IR

A syntax tree says what the programmer wrote. A compiler IR should make decisions that the backend can use directly. Resolve `score` through the typedef, assign the parameter a type, and make the multiplication and addition explicit instructions.

## Read the typed instructions

```xpath
/module/function/*
```

<BookExercise :config="{&quot;engine&quot;:&quot;xpath&quot;,&quot;program&quot;:&quot;\/module\/function\/*&quot;,&quot;source&quot;:&quot;c-lab\/ir.xml&quot;,&quot;method&quot;:&quot;xml&quot;}" />

::: details Run in a terminal

```sh
# From spikes/c-bootstrap, after creating the syntax tree.
sxml xquery --method=xml --context-item=/tmp/sxml-c-syntax.xml \
  --output=/tmp/sxml-c-ir.xml lower.xq
```

:::

Follow the result of the multiply into the add, then the result of the add into the return. The compiler models the parameter with a local slot and a load. An LLVM optimization can later remove that traffic. Inspecting the unoptimized tree lets you check the frontend without depending on an optimization.

## Model what an operand refers to

A lowerer typically gives each computed value an identifier. Use XQuery to check that each instruction’s local operands refer to a definition. This exercise inspects the three arithmetic values and the final return in the sample IR.

```xquery
let $body := /module/function
let $definitions := $body/*/@id ! ('%' || string(.))
return <check>{
  for $op in $body/(binary | return)
  let $reads := ($op/@left, $op/@right, $op/@value) ! string(.)
  return <instruction name="{($op/@op, name($op))[1]}"
    local-operands="{string-join($reads[starts-with(., '%')], ', ')}"
    all-defined="{every $read in $reads[starts-with(., '%')]
                  satisfies $read = $definitions}"/>
}</check>
```

<BookExercise :config="{&quot;engine&quot;:&quot;xquery&quot;,&quot;program&quot;:&quot;let $body := \/module\/function\nlet $definitions := $body\/*\/@id ! ('%' || string(.))\nreturn &lt;check>{\n  for $op in $body\/(binary | return)\n  let $reads := ($op\/@left, $op\/@right, $op\/@value) ! string(.)\n  return &lt;instruction name=\&quot;{($op\/@op, name($op))[1]}\&quot;\n    local-operands=\&quot;{string-join($reads[starts-with(., '%')], ', ')}\&quot;\n    all-defined=\&quot;{every $read in $reads[starts-with(., '%')]\n                  satisfies $read = $definitions}\&quot;\/>\n}&lt;\/check>&quot;,&quot;source&quot;:&quot;c-lab\/ir.xml&quot;,&quot;method&quot;:&quot;xml&quot;}" />

Change the query to require definitions to precede their uses. That check suffices for this straight-line body. For branches and loops, the general rule is dominance. A value must be available along every control-flow path that reads it.

## Keep lowering decisions testable

Try adding a second argument, then compare the resolved parameters and the value returned. For control flow, add a conditional and test both paths. Lowering a C short-circuit expression to two always-evaluated operands would be wrong, even if it happens to agree on pure arithmetic. Use fixtures with observable side effects once the compiler supports them.

Types eventually affect the calling convention too. An integer can use one register. A struct’s size and field types can change whether it travels in registers or through memory. Keep those rules in the [type and layout layer](https://github.com/tinyactors-dev/sxml/blob/main/spikes/c-bootstrap/types.xqm). The [emitter](/book/c-emit) should consume those decisions.

