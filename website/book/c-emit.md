<!-- Generated from docs/book/book.xml. -->

# Emit LLVM IR and test the object

The XSLT stylesheet matches operations in the typed XML. Each template prints the representation LLVM expects for that operation. For example, the return template emits the return type and operand already present in the XML.

## Run the real emitter

<BookExercise :config="{&quot;engine&quot;:&quot;xslt&quot;,&quot;program&quot;:&quot;&quot;,&quot;source&quot;:&quot;c-lab\/ir.xml&quot;,&quot;file&quot;:&quot;c-lab\/emit.xsl&quot;}" />

::: details Run in a terminal

```sh
# From spikes/c-bootstrap, after lowering.
sxml transform --output=/tmp/sxml-c-example.ll emit.xsl /tmp/sxml-c-ir.xml
clang -Wno-override-module -O0 -x ir -c /tmp/sxml-c-example.ll -o /tmp/sxml-c-example.o
```

:::

```text

define i32 @twice_plus_one(i32 %arg.x) {
entry:
  %param.x = alloca i32
  store i32 %arg.x, ptr %param.x
  %n22 = load i32, ptr %param.x
  %n24 = mul i32 %n22, 2
  %n29 = add i32 %n24, 1
  ret i32 %n29
}

```

## Check from an independently compiled caller

```c
extern int twice_plus_one(int);

int main(void) {
    return twice_plus_one(20) != 41 ||
           twice_plus_one(-3) != -5 ||
           twice_plus_one(0) != 1;
}
```

Save the caller as `/tmp/sxml-c-check.c`. Compile and link it with `clang /tmp/sxml-c-check.c /tmp/sxml-c-example.o -o /tmp/sxml-c-check`. The executable should exit zero. The test checks the actual calling convention and result across separate compilation. It also gives you a compact target when changing a grammar rule or IR instruction.

Next, [replace part of the compiler’s own host build](/book/c-bootstrap) and repeat the same check at a larger scale.

