# Performance work

Use native instruction counts for evaluator and runtime experiments. Count
executed instruction references with Callgrind's `Ir` event from a C driver.
Keep parsing, compilation, fixture preparation, warm-up, and verification
outside the measured region unless one of them is the operation under study.
Build comparisons with the same compiler, flags, and inputs.

1. **Start with a workload.** Pick a query, transform, or validation that
   resembles real use. Check the result independently. Use different input
   shapes where an algorithm might scale differently, such as a wide graph
   and a chain.
2. **Count and attribute.** Record the whole operation before optimizing.
   Use the call graph to identify which stages account for a material share.
   Estimate how much the whole workload can gain if the candidate work goes
   away. If a local counter improves and the representative workloads
   barely move, record the result and test the next hypothesis.
3. **Run controls before redesigning the runtime.** Keep the workload and
   result fixed. Change one boundary at a time, such as fusing a loop while
   retaining XDM values, then changing the representation. Charge setup or
   conversion to any proposed optimization that repeats it in production.
4. **Implement and verify.** Put a proven improvement in the shared
   evaluator or IR pass where the semantics are shared. State the conditions
   under which it applies. Exercise errors, result order, demand and limits,
   and run the relevant language tests. Recount the original workloads
   through their normal entry points and report regressions alongside gains.
5. **Record the decision.** Save the fixture, run command, compiler and
   flags, instruction counts, and the reason for proceeding. Revisit small
   operations when the profile shows they matter to a target workload.

In the graph experiment, removing a task copy and redundant map lookups
saved roughly 5% overall. Fusing the adjacency scan with membership checks
more than halved the instruction count on the wide graph. Rebuilding an
ordered visited map in bulk helped the wide graph and cost more on the
chain. Those controls made loop fusion a stronger candidate than further
tuning of individual lookups, and showed where a bulk map strategy would
need a workload-sensitive choice.

[Native benchmark driver and results](../tests/bench/instructions/README.md)

## Consumer requirements in the compiler

The XMark controls tested two requirements across three reports. A
consumer can ask for a reduction, such as a count by key, or ask for
just the fields it reads. The extraction control also showed that
evaluating the filter before projecting return fields can save work and
preserve which rows are allowed to raise errors.
[Controls and instruction counts](../tests/bench/instructions/basex/README.md#consumer-demand-controls)

### Current hooks

- The IR demand pass already propagates bounded prefixes for `exists`,
  `empty`, `head`, cardinality checks, and some positional operations.
  It can defer a single-use binding for a compatible reader.
  [IR demand pass](../src/ir_loop_passes.c)
- The machine can pull from resumable producers such as `generate`,
  `filter`, `for-each`, `take-while`, and `scan`. It also has a
  compiled forward path and a fused map evaluator.
  [Evaluator](../src/evaluator.c) · [Resumable functions](../src/function_library_higher_order.c)
- `count` asks the resulting XDM sequence for its length. That can be
  cheap for a range or materialized vector. A filtering producer
  generally has already built its result by this point.
  [Sequence functions](../src/function_library_sequence.c)
- XQuery grouping builds tuple arrays and then reconstructs group
  members. XSLT `group-by` uses that grouping logic with a different
  population and group interface. The shared grouping layer is a place
  to add an accumulator when the only use of a group is a reduction.
  [XQuery grouping](../src/xquery_flwor.c) · [XSLT grouping](../src/xslt_group_internal.h)

### Requirements to propagate

| What the consumer can send | Where it applies | What the compiler must preserve |
| --- | --- | --- |
| Existence, failure witness, or a bounded prefix | `exists`, `empty`, `some` and `every`, `head`, positional filters, cardinality checks | Focus, order, the permitted stopping point, and observable errors. Two items can suffice for a cardinality check. Effective boolean value also depends on the item kind. |
| Cardinality or an ordered reduction | `count`, `sum`, `avg`, `min`, `max`, selected `fold-left` and `fold-right` uses | Value conversion and errors, empty-input results, numeric promotion and rounding, collation, and the prescribed accumulation order. Cardinality alone can use producer length metadata when it is exact. |
| One reduction per key, or key membership only | Correlated equality filters, `group by`, `xsl:for-each-group`, and existential joins | Equality rules, collation, empty and multi-valued keys, per-row duplicate handling, and group or output order. An escaping group member or a call to `current-group()` may require actual items. |
| Particular fields, values, or node identities | XPath paths, FLWOR bindings, XSLT `select` and sequence constructors, fixed map and array lookups | Raw text is a valid shortcut only for a proven string-value shape. Atomization can return typed or multiple values. Conditions still guard evaluation of unused branches. |
| Rank bounds and ordering or uniqueness requirements | `head(sort(...))`, top-`k` selections, document order, set operators and `distinct-values` | Sort keys, first or stable ties where specified, duplicate rules, and whether the consumer uses `position()`, `last()` or observable node order. A proven ordered producer can supply that fact to the consumer. |
| Forward consumption with a known buffer bound | `fold-left`, `string-join`, windows, adjacent grouping, and streamed output | Functions can require all items, lookahead, rollback, or revisiting an item. Prove the bound from the operation and its callback before replacing a buffer. |

Attach these requirements to the **use of a binding**. A binding can
have several readers, and each required result must remain available.
The compiler also needs forward facts from the producer, such as exact
size, sortedness, distinctness, known keys, and available node fields.
Only choose a specialized plan when those facts and the consumer's need
justify it. Eligibility includes how evaluation crosses a predicate, a
type conversion, a catch boundary, or an unknown function call.

The first implementation worth measuring is a count consumer for a
single-use filter. Connect it to the existing exact string equality
index and test repeated probes separately from index construction.
Use the same reduction interface for a grouping where member bindings
are read only by `count`. Carry the field requirements through existing
`STEP`, `MAP`, and `FILTER` expressions so extraction can defer return
fields until the predicate succeeds. Those three uses exercise the
design before it needs a new general-purpose IR.

### Existing IR versus a physical execution plan

The follow-up experiment kept the shared IR and used a scratch evaluator
build. A sole `count` reader could ask an indexed filter for a scalar.
For a proven whole-predicate equality and a compatible string hash probe,
the index could answer with a count of matching positions. A separate
arena cursor handled exact-name child and attribute steps without
constructing full node descriptions. None of these experiments needed a
new expression kind.
[Measurements](../tests/bench/instructions/basex/README.md#existing-ir-experiment)

Keep the current IR for query semantics, ordinary execution, and
fallback. For bigger gains, prototype a small physical plan attached to
an eligible region. It should represent the row stream and what it
delivers, so the evaluator can run a loop over node handles, borrowed
strings, and typed scalars. Each operator can carry the order and
multiplicity it guarantees. A boundary turns values into XDM when the
surrounding IR observes them.

One possible join plan is below.

```text
purchases := scan(doc, /site/closed_auctions/closed_auction)
counts    := hash_count(purchases, keys = buyer/@person,
                        once_per_input_row_and_key, codepoint)
people    := scan(doc, /site/people/person, document_order)
report    := text_sink(people, separator = LF)
               id := project(@id)
               emit(id, "|", lookup_or_zero(counts, id))
```

The grouping report can reuse `scan` and `hash_count`, then sort the
grouped keys. Extraction can use `scan`, `project(price)`,
`filter(decimal(price) >= 100)`, and a later
`project(itemref/@item, buyer/@person)` feeding the same text sink.
Field reads remain on the correct side of the predicate. Borrowed
strings stay tied to a live tree. Schema types, collations, focus,
duplicate semantics, error boundaries, and step budgets stay under
explicit eligibility checks. A physical plan that cannot prove those
properties uses the original IR.

### Register extraction prototype

The `xquery` compiler now emits a physical register plan for the
supported three-field extraction pattern. The plan holds node numbers,
borrowed text, and a predicate in fixed slots. The matching rules use
resolved names, a nonnegative integer threshold, and the actual
built-in calls in the original IR.

```sh
build/release/apps/sxml xquery --explain tests/bench/instructions/basex/extract.xq
```

The diagnostic shows `ReadField price`, `DecimalGE`, and the branch
before the two return-field reads. The candidate runs on a completed
arena tree and emits one XDM string. Flat untyped values and short
unsigned decimal lexicals take the register path. Typed values,
complex or repeated fields, signed or otherwise unsupported decimals,
and custom step limits use ordinary evaluation. The report buffer is
private until completion, so a failed guard can discard partial rows
before the fallback runs.
[Native instruction measurements](../tests/bench/instructions/basex/README.md#register-extraction)

### Register VM roadmap result

The extraction, grouping, and join plans now share a verified register
format. Extraction composes variable field projections and literal text.
Grouping and joining use the same keyed accumulator. The join keeps
input document order and counts each input row once for each matching
key. The compiler recognizes count, existence, and emptiness consumers
of ordered paths and eligible filtered paths. Witness plans can stop
after one result. Multiple eligible function or template regions can
carry their own plans.

XPath, XQuery, and XSLT use the shared executor. CLI traces confirmed
register execution for the same XPath and XSLT count. The slower decimal
instruction path calls the ordinary cast and value comparison. The
semantic evaluator retains responsibility for reporting any failed
guard, unsupported type or collation, and caller-supplied step limits.
A private register region can deliver a completed XDM value to a caller
or constructor. Streaming and updating boundaries stay in the shared
IR evaluator.

At runtime, small keyed reductions keep their table inline and promote
to a hash table when keys accumulate. An eligible attribute count can
scan or use the existing document index. A witness search reuses a
warm index and uses early scanning on a cold tree. The count instruction
also branches directly to its next cursor step. The native instruction
benchmarks cover the original reports, larger inputs, duplicate keys,
and cold and warm lookups.
