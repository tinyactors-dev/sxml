# Native instruction counts

This C driver calls sxml’s public C API and counts Callgrind’s `Ir` event
(executed instruction references). Each count covers three evaluations,
including release of the returned values. It excludes fixture generation,
input parsing, adjacency construction, compilation, one warm-up evaluation,
and output verification. XSLT constructs the result tree in the measured
region. XSD validates against the compiled schema and constructs the
annotated copy in the measured region.

The graph and XML audit use the same fixtures and checksums as the
earlier tree and graph experiments. The XSLT input is a 4,095-node XML tree
with conditional template rules for its directories and files. The XSD input
has 4,095 inventory entries with an assertion over three typed attributes
on each entry.

## Run

Install Valgrind with its development headers. Run the build from the
repository root using the same compiler and flags for both revisions.

```sh
cmake -S tests/bench/instructions -B build/instructions -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/instructions --target instruction_bench
for workload in graph xml xpath xslt xsd; do
  valgrind --tool=callgrind --collect-atstart=no \
    --callgrind-out-file="build/instructions/$workload.callgrind" \
    build/instructions/instruction_bench "$workload" || exit
done
rg '^summary:' build/instructions/*.callgrind
```

Save the baseline executable or use a separate build directory before
rebuilding with a change. The same driver can link both revisions.

## Measured change

Native x86-64, Clang 22.1.8 Release (`-O3 -DNDEBUG`), Callgrind 3.24.0.
The baseline library is `5f85c3202`. Both versions passed the result checks.

| Workload | Baseline instructions | Updated instructions | Reduction |
|---|---:|---:|---:|
| Dependency graph BFS | 539,325,643 | 511,613,905 | 5.14% |
| XML permissions audit | 281,861,273 | 265,669,037 | 5.74% |
| Directory index XSLT | 809,669,265 | 792,879,540 | 2.07% |
| Inventory XSD assertions | 781,998,198 | 777,796,728 | 0.54% |

The staged graph builds used 527,682,157 instructions after removing the
extra operand-task copy and IR lookup, then 518,998,135 after streamlining
map membership and insertion. The graph figure in the table also includes
the inline integer arithmetic path.

## Traversal fusion and representation

The following controls use the same native binary and count three passes,
as above. The wide graph has 4,095 vertices and 11 reachable layers. The
chain has 511 vertices and 383 reachable layers, with back edges, self
loops, and an unreachable component. Every measured result matches the
wide checksum of 30,144,301 or the chain checksum of 18,800,704.

| Workload argument | Wide graph | Chain | Work in the measured region |
|---|---:|---:|---|
| `graph` | 511,742,467 | 66,450,282 | The normal XQuery evaluator |
| `graph-fused-scan` | 247,708,715 | 49,785,362 | C scans real XDM adjacency and membership, then calls the same XQuery deduplication, merge, and scoring once per layer |
| `graph-fused-xdm` | 179,313,506 | 16,402,634 | C evaluates the entire layered BFS with real XDM adjacency and persistent visited maps, using an integer buffer to deduplicate candidates |
| `graph-dense-lookup` | 163,285,826 | 15,469,589 | The same C BFS uses direct indexed membership and still constructs every persistent visited map |
| `graph-bulk-snapshots` | 32,135,135 | 58,410,347 | The same C BFS uses XDM membership and builds a new ordered XDM map from all visited entries once per layer |
| `graph-dense-seen` | 3,107,654 | 268,688 | The C BFS uses private dense visited storage and the original XDM adjacency |
| `graph-packed` | 746,765 | 100,937 | The C BFS uses private dense visited storage and prepacked adjacency |
| `graph-pack-on-entry` | 4,577,836 | 400,012 | The packed variant includes conversion from XDM at the start of every evaluation |

Use the Callgrind command above with the workload argument from the table.
Append `chain` after the workload to select the narrow graph.

The persistent-map control and the bulk control both produce an immutable,
ordered snapshot per layer. Bulk reconstruction works well on the wide
graph and costs 3.6× as many instructions as sharing persistent updates on
the chain. Dense state is applicable to this benchmark because IDs are
bounded integers and the map is internal to the traversal. Packing the
adjacency on entry costs more than traversing the original XDM array for
either fixture.

| XML audit argument | Instructions | Work in the measured region |
|---|---:|---|
| `xml` | 265,669,037 | The normal XQuery evaluator |
| `xml-fused-xdm` | 45,901,202 | C walks the original sxml tree, atomizes attributes and casts with the ordinary runtime |
| `xml-fused-text` | 26,876,708 | The same traversal casts text directly using the runtime's lexical cast for untyped attributes |

The XML controls match the audit checksum of 2,621,382 and use the same
parsed tree. These C controls are implementations of the benchmark
queries over their fixture inputs. A production optimizer would need to
prove or guard the conditions each control assumes before selecting a
specialized path.

## Shared evaluator fusion

The shared evaluator now runs eligible map bodies in one C loop. It handles
bounded chains of bindings and conditionals whose leaves need no evaluator
suspension. A nested tail map can write to its parent's builder when both
traversals consume their complete inputs. The evaluator also handles
singleton XML axes and integer array indices directly. A guarded membership
kernel can test inline integer keys against an existing XDM map using the
same ordering and step budget as the original expression. Queries with
unsupported bodies, cursor delivery, or prefix demand use the existing
execution path.

These are counts from the normal compiled queries, transform and validator.
Both builds include the earlier runtime improvements above. Neither build
uses the hand-written C traversal controls.

| Workload | Before fusion | After fusion | Change |
|---|---:|---:|---:|
| Wide graph | 511,742,467 | 333,746,956 | −34.8% |
| Chain graph | 66,450,282 | 55,034,928 | −17.2% |
| XML permissions audit | 265,669,037 | 248,089,088 | −6.6% |
| Directory index XSLT | 792,879,540 | 797,137,839 | +0.54% |
| Inventory XSD assertions | 777,796,728 | 777,501,888 | −0.04% |

The generic fused loop alone used 395,707,801 instructions on the wide
graph in a scratch build with the integer membership kernel omitted.

[Performance workflow](../../../docs/PERFORMANCE.md)

[BaseX comparison on XMark](basex/README.md)

## Integer casts of untyped attributes

The XPath inventory query totals the `units` attributes of 4,095 entries
with `cast as xs:integer`. The XQuery permissions audit uses the
`xs:integer()` constructor for each node's policy and byte count.
For a single untyped attribute, both forms now pass the attribute's
text directly to the existing integer parser. The ordinary atomization
path still handles schema-typed attributes and other inputs.

| Three evaluations | Before | After | Instruction reduction |
| --- | ---: | ---: | ---: |
| XPath inventory total | 65,015,954 | 54,420,638 | 16.3% |
| XQuery permissions audit | 245,069,685 | 227,329,959 | 7.2% |
| XQuery dependency graph | 332,674,781 | 332,674,781 | 0% |

The comparison uses the same x86-64 Clang 22.1.8 Release build and
fixtures, with the original evaluator object relinked for the baseline.
Both builds verified the inventory total of 8,407,035, the audit total of
2,621,382, and the graph checksum of 30,144,301.

## Cold XPath and XQuery compilation

Build `instruction_compile` and pass the language and a query file.
Each counted compilation starts with a fresh processor. File I/O and
processor initialization are outside the measured region.

```sh
cmake --build build/instructions --target instruction_compile
valgrind --tool=callgrind --collect-atstart=no \
  --callgrind-out-file=build/instructions/compile-workbook.callgrind \
  build/instructions/instruction_compile xquery docs/book/workbook/compile.xq
```
