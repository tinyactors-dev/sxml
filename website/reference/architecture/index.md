# Architecture

[C bootstrap experiment](./c-bootstrap) follows the work to compile SXML's
C sources with a compiler written in SXML.

## Query execution

SXML lowers XPath, XQuery, and XSLT into a shared intermediate representation (IR). The evaluator executes that IR and implements XDM values, function calls, and error handling. The register VM complements it by executing eligible regions over arena node handles, scalar values, and compact operator state.

The compiler retains the original IR for each selected region. If a runtime input needs general XDM evaluation, the evaluator can discard the register plan’s private state and execute the original region. The `xquery --explain` command displays the compiled plan.

## Recent query benchmarks

These counts measure native instructions in query evaluation. The older
checkpoints and current runs used the same inputs and produced identical
outputs.

| Query | Older checkpoint | Current |
| --- | ---: | ---: |
| Workbook compiler query | 3,166,099,509 | 1,985,687,859 |
| C experiment query on preprocessed `memory.c` | 779,220,819 | 570,547,108 |

Recent execution changes include [child and attribute counts](#counting-children-and-attributes-without-building-sequences),
[sibling counts by rank](#counting-siblings-by-rank),
[reused integer attribute values](#reusing-parsed-integer-attributes-across-scans),
and [closed-form integer sums](#summing-an-integer-polynomial-without-iterating-the-range).

## Register VM development

| Milestone | What we’re measuring |
| --- | --- |
| Reusable register programs | Variable projections and separators share a verified program format. |
| Reductions and joins | Grouping and joining share keyed counters. |
| Region selection | Counts and witnesses use scalar sinks. The compiler recognizes equivalent tail bindings across query languages. |
| Shared semantics | XPath and XSLT execute the same scalar plans. Shared casts, result delivery, and guarded fallback preserve semantics. |
| Plan selection and tuning | The executor chooses early scans, persistent indexes, or temporary hash state and fuses counted loop tails. |

### 1 December 2026 · Extraction prototype

The original XMark extraction query compiles to an 11-instruction program. It reads the price, tests the threshold, then reads the item and buyer only for rows that pass. The program delivers one XDM string to the normal evaluator.

| Three evaluations | Ordinary SXML | Register plan |
| --- | ---: | ---: |
| XMark, 288 closed auctions | 22,989,187 | 1,273,567 |
| Four copies, 1,152 closed auctions | 91,632,207 | 4,947,721 |

Callgrind counts native instructions after the document is loaded and the query is compiled. The original report matched BaseX byte for byte. The scaled report matched ordinary SXML. The prototype specializes flat untyped XML and short unsigned decimals. Other input shapes use the original IR.

The comparison uses Clang Release builds and one warm-up before the three measured evaluations. Parsing, query compilation, and output serialization are outside the measured region. The report string is built inside it.

### 1 December 2026 · Shared projection and keyed counts

The extraction compiler accepts different field paths, thresholds, literal text, and row separators. A verifier checks register initialization across branches and cursor and buffer use before the evaluator can run a program.

Grouping and joining now share the keyed-count operation. Grouping sorts the keys it emits. The join counts each purchase once per buyer key and probes the table in people order. All three reports use the normal XQuery entry point and match BaseX byte for byte.

| Original XMark, three evaluations | Ordinary SXML | Register plan |
| --- | ---: | ---: |
| Extract auctions by price | 22,989,187 | 1,343,665 |
| Count items by location | 40,586,594 | 2,483,341 |
| Count purchases per person | 65,328,552 | 3,494,270 |

Each register run rebuilds its query-local state. The join also passed a fixture with repeated keys, empty keys, absent keys, and non-ASCII text.

### 1 December 2026 · Shared evaluator and plan selection

The compiler now finds eligible regions in function and template bodies as well as the main query. Counts, existence checks, and empty checks can consume a cursor directly. An existence check stops when the cursor produces a witness. XPath and XSLT both executed the same register count over the XMark fixture.

Field reads still happen behind their original predicates. The decimal instruction uses the ordinary SXML cast and comparison outside its inline lexical range. If a cast fails, the original IR reports the error at the original location. A completed register result goes through the ordinary evaluator’s value and constructor delivery boundary. Streamed and updating regions keep their semantic evaluator.

Attribute reductions can reuse the loaded tree’s document index. On a cold tree, a witness search scans to the first match. Repeated counts can build the index and amortize the setup cost. Small grouping and join tables start inline and promote to a hash table as the distinct key count grows.

From a native development build, inspect a scalar plan with:

```sh
sxml xquery --explain --expression='exists(/catalog/book)'
```

The plan shows cursor sources, field reads, branches, the output or reduction sink, and the runtime eligibility checks. Compilation and the register verifier also share the ordinary allocation error contract.

| Original XMark, three evaluations | Ordinary SXML | Register plan | Reduction |
| --- | ---: | ---: | ---: |
| Extract auctions by price | 22,989,187 | 1,359,901 | 16.9× |
| Count items by location | 40,586,594 | 2,501,590 | 16.2× |
| Count purchases per person | 65,328,552 | 3,531,059 | 18.5× |

On the four-copy fixtures, the grouping plan used 7.87 million instructions and the join used 14.11 million. Both matched ordinary SXML. The original reports matched BaseX. The ordinary person-name lookup stayed at about 4.30 million instructions.

Counting matching person IDs took 4.43 million instructions across three runs starting with a cold document index and 28,783 with an already built index. The cold existence check took 29,913 instructions across three runs, using early scans. These results separate index setup from its later use.

## Integer casts in XPath and XQuery

An untyped XML attribute supplies its text as its typed value. For a
single untyped attribute, the evaluator passes that text directly to the
integer parser for both `cast as xs:integer` and `xs:integer()`. When a
schema supplies the attribute's type, the evaluator obtains its typed
value before casting. The tests cover a Boolean attribute cast to an
integer, invalid lexical values, and integers wider than 64 bits.

| Three evaluations | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| XPath inventory total | 65,015,954 | 54,420,638 | 16.3% |
| XQuery permissions audit | 245,069,685 | 227,329,959 | 7.2% |
| XQuery dependency graph | 332,674,781 | 332,674,781 | 0% |

Callgrind measured evaluation and release of the results in Clang
22.1.8 Release builds. Each query was compiled before measurement.

## Descendant queries over preorder ranges

An arena tree already numbers nodes in document order. Every subtree
occupies a contiguous interval. For an exact element name, the first
scans read only the fields needed to identify matching elements and skip
attributes. Once the tree has seen enough scan work to cover its size
twice, it can build an index of sorted node numbers for each expanded name.
Two binary searches restrict the numbers for a name to the requested
subtree. The index is bounded to trees of at most one million stored nodes.

For a single origin the result can borrow that immutable range. The
sequence retains the tree once, exposes its length to `count()`, and
produces node items as consumers read it. Its order is already known.
Schema-constrained tests, wildcards, JSON trees, and other tree
implementations use the general evaluator. Multiple origins still follow
the ordinary merge and deduplication rules.

| Three XQuery evaluations | Before | After | Reduction |
| --- | ---: | ---: | ---: |
| XMark counts of items and description markup by region, new document | 34,618,762 | 5,382,133 | 6.4× |
| Four name counts in a 24,448-person catalog, new document | 251,820,452 | 22,694,218 | 11.1× |
| Same catalog counts, after three warm-up evaluations | 251,820,982 | 66,991 | 3,759× |
| Single missing-name count in that catalog, new document | 52,766,107 | 4,357,717 | 12.1× |

Callgrind measured native execution and result release after parsing the
input and compiling the query. The new-document rows include any index
work during the three measured evaluations. The missing-name row uses
scans throughout. Serialized results matched before and after the change.
The XPath inventory and XQuery permissions benchmarks used 0.05% and
0.22% more instructions respectively. The dependency graph was unchanged.
The queries are in
[the instruction benchmark suite](https://github.com/tinyactors-dev/sxml/tree/main/tests/bench/instructions/basex).

## Child and attribute steps over node numbers

A path still paid to make an XDM item for every match, retain its tree,
and read the result again to check that it was sorted. Named child and
attribute steps on one arena tree can now pass packed 32-bit node numbers
to the next step. The sequence retains the tree once, and the next step
can read the numbers directly. A path can skip the document-order pass
when its result numbers are strictly increasing. Paths through nested
origins can interleave children, so those results still go through the
normal sort and deduplication.

| Three evaluations | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| XQuery catalog names, count and endpoints | 156,197,208 | 68,083,518 | 56.4% |
| XQuery catalog IDs, count and endpoints | 114,507,832 | 69,093,132 | 39.7% |
| XPath inventory total | 54,445,286 | 43,504,037 | 20.1% |
| XQuery permissions audit | 227,822,952 | 204,841,734 | 10.1% |
| XQuery dependency graph | 332,674,781 | 332,714,478 | 0.01% more |

An experiment that changed only the existing fused path made the ID
query cheaper but left the names query nearly unchanged. Keeping node
numbers across individual axis steps let both benefit, even where the
compiler still uses ordinary IR.

## Positional predicates on sequences with a known length

The evaluator already obtains the context length for `last()` and has a
way to read a positional slice of a stored sequence. A predicate that
reads this length directly can select the final item by index. A
comparison such as `position() eq last()` or `position() lt last()` can
use the same length as a bound. The shortcut preserves the sequence's
order, including the direction of a reverse-axis predicate. Lazy and
concatenated inputs use the regular predicate loop.

| Three XQuery evaluations | Before | After | Reduction |
| --- | ---: | ---: | ---: |
| Catalog names, count and endpoints | 68,083,518 | 17,696,289 | 3.8× |
| Catalog IDs, count and endpoints | 69,093,132 | 18,705,903 | 3.7× |
| `(1 to 1000000)[last()]` | 2,046,022,555 | 19,804 | 103,313× |
| `(1000000 to 2000000)[position() eq last()]` | 5,127,027,488 | 20,078 | 255,355× |

The range queries isolate the positional operation. Their input already
stores just its endpoints, so the optimized evaluator does constant work.
All four results matched the baseline.

## Reusing private map paths during assembly

Persistent maps keep two balanced trees, one for key lookup and one for
entry order. Ordinary updates copy the path in each tree so previous
maps stay usable. While `map:build` or `map:merge` assembles a private
result, it can reuse an unshared prefix of each path. The path is copied
from the first shared node down, and balancing still uses the existing
rotations. Reference counts protect the input maps and any subtrees
shared with them.

| Three XQuery evaluations | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| Build a map with 10,000 integer keys | 646,989,358 | 246,308,154 | 61.9% |
| Merge into a 2,000-entry seed with overlapping keys | 717,337,477 | 319,770,236 | 55.4% |
| Wide dependency graph | 332,843,040 | 233,270,286 | 29.9% |
| Chain dependency graph | 54,606,967 | 54,892,387 | 0.52% more |

The wide graph adds several entries per layer and can reuse the paths
created within a merge. The chain usually adds one entry and keeps the
cost of copying its shared paths. Both graph checksums matched. Tests
also check two results branched from the same seed, key order, and
cleanup after injected allocation failures.

## Aggregates over integer ranges

An integer range already stores its two bounds. `min()` and `max()` can
read those bounds, `avg()` can use their mean, and `sum()` can multiply
the midpoint or the sum of an endpoint pair. These operations use
SXML's exact integer and decimal arithmetic. Argument checking can
recognize a stored range as a sequence of multiple integers without
asking for its precise length, which matters for the full signed
64-bit interval.

Computing all four aggregates over `-100000 to 200000` took 1,610,772,402
native instructions over three evaluations before the change and
68,255 after it, about 23,600× fewer. The result was identical. Tests
cover ascending and descending ranges, an empty range with the
`sum()` fallback argument, half-integer averages, and sums wider than
64 bits.

## Integer reductions in the register VM

The compiler can connect a per-item integer projection to a sum. The
register program reads the input once, casts or computes each value,
and adds it to an integer accumulator. The map of projected values and
the function's argument coercion never need to materialize. The same
instructions serve XPath and XQuery.

The first plans cover integer casts and one integer arithmetic
operation per item. They use stored input sequences and can read flat,
untyped XML values directly. When a value, intermediate result, or sum
requires wider arithmetic, the program discards the accumulator and
uses the original IR. That also preserves the errors for malformed
lexical values and division by zero.

| Three evaluations | Before | After | Reduction |
| --- | ---: | ---: | ---: |
| XPath inventory sum over cast XML attributes | 43,503,911 | 8,792,201 | 4.9× |
| XQuery sum of a multiplication over 300,001 integers | 1,813,696,020 | 252,622,495 | 7.2× |

The permissions audit and dependency graph instruction counts stayed
the same. Those queries do not use this form of reduction. All results
matched their baselines.

The same reducer can now open a named child and attribute path directly.
For the inventory sum, the cursor reads `/inventory/entry/@units` and
hands each attribute to the cast instruction. Eliminating the boundary
between path and projection brought the count from 8,792,201 to
7,340,936, a further 16.5% reduction. The permissions and graph control
counts both rose by less than 0.01%.

## Inline integer casts in the ordinary evaluator

The ordinary evaluator now shares the register VM's lexical integer
reader. It reads a flat untyped element or attribute directly from the
arena and uses the existing cast when the value needs wider arithmetic,
schema-aware atomization, or an error report. Mixed element content still
follows the XML string-value rules. The XQuery permissions audit dropped
from 204,749,583 to 185,345,301 instructions over three evaluations, a
9.5% reduction with the same checksum.

## Cold query compilation

A cold compile was spending instructions parsing native function
signatures such as `xs:anyAtomicType*` again for each function that
uses them. The function library now resolves canonical built-in types
directly and caches resolved signature text within each processor.
Composed types still use the XPath grammar. Signature views keep the
same lifetime, and the cache lives in the existing row allocation.

| Three fresh-processor compiles | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| XPath inventory sum | 1,519,963 | 757,182 | 50.2% |
| XQuery XMark join | 6,189,789 | 4,623,036 | 25.3% |
| XQuery workbook compiler | 126,263,641 | 113,925,725 | 9.8% |

These counts include parsing, static analysis, code generation, and
release of the compiled query. The harness prepares the three processors
and reads the source before counting. It does not evaluate the queries.
The workbook query's remaining profile is dominated by parsing and
construction of the abstract syntax tree.

In a later single compilation of the workbook query, the compiler entry
point took 21,717,762 native instructions. Parsing and AST construction
accounted for 15,768,533. This profile covers query creation, with query
execution measured separately in the table above.

## Register reductions inside a function body

A scalar register plan can bind its result to a local slot and return
control to the remaining IR. The compiler uses the demand pass's
single-reader information to omit intermediate bindings. A binding
that is also read later still produces its ordinary value.

This lets reductions run inside user-defined functions. The dependency
graph fixture uses one to score each frontier before the recursive
call. The wide graph went from 233,073,564 to 216,525,810 instructions
over three runs. The chain went from 54,838,393 to 51,103,100.
Both checksums matched.

The AST builder now reads token fields during its existing walk over
the concrete syntax tree. Previously each represented node started a
second cursor to find its immediate token children. The single walk
keeps an explicit depth stack so it can distinguish a token's direct
parent from a grammar wrapper that has no AST node.

| Three fresh-processor compiles | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| XPath inventory sum | 758,879 | 694,888 | 8.4% |
| XQuery XMark join | 4,627,393 | 4,147,036 | 10.4% |
| XQuery workbook compiler | 113,960,635 | 99,340,074 | 12.8% |

The parser suites passed, including XPath at 20,000 levels of nesting,
XQuery, Full Text, and XSLT patterns. The full QT4 XPath and XQuery
reports matched the comparison build's result for every test set.

## Bulk map merges

When a merge adds a substantial number of entries, it can build one
ordered entry block with a hash index. This avoids assembling an
intermediate persistent map for each key. The result retains the first
key and its insertion position. The duplicate policy chooses whether
to keep its first or last value. Small merges still share their largest
input's persistent tree.

| Three XQuery evaluations | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| Merge into a 2,000-entry seed with overlapping keys | 319,770,236 | 159,418,430 | 50.1% |
| Wide dependency graph | 216,525,810 | 183,930,827 | 15.1% |
| Chain dependency graph | 51,103,100 | 51,191,022 | 0.17% more |

All outputs matched. The merge tests also cover duplicate values with
different numeric key types and check that entry order is preserved.

## Summing a transformed range without walking it

A register program can recognize when its integer projection preserves
an arithmetic progression. Adding a fixed integer, subtracting in
either direction, and multiplying by a fixed integer leave a constant
stride between the results. The reducer projects the two endpoints
and uses the input length to compute the sum. It uses the regular
register loop if the input is another sequence or the calculation
needs wider integers.

For the XQuery benchmark that multiplies each of 300,001 integers by
three before summing, three evaluations dropped from 252,622,495
instructions in the register loop to 21,230. The result matched the
loop. Tests cover a descending input, negative multipliers,
subtracting the input from a constant, and a square that still
requires per-item evaluation.

## Joining overlapping descendant ranges before reading nodes

A path from several roots can ask for the same descendant many times
when one root contains another. The evaluator can now skip contained
intervals when the roots are stored in document order on one tree.
It visits each remaining subtree once and emits ordered node numbers.
A positional filter still sees its own axis results for each origin.

| Three XQuery evaluations from a new document | Before | After | Reduction |
| --- | ---: | ---: | ---: |
| Count items below 1,024 nested sections | 567,669,353 | 506,739 | 1,120× |
| Catalog descendant counts | 22,693,247 | 11,095,737 | 2.0× |
| XMark descendant report by region | 5,372,837 | 4,873,281 | 9.3% fewer |

Counts and document order matched. Tests also cover overlapping
`descendant-or-self` intervals, disjoint roots, and individual
`[1]` predicates.

## Reading the last node without building the axis result

For an exact name test on a forward child, attribute, or descendant
axis, `[last()]` needs one node. The evaluator can find it by starting
at the end of the axis. For descendants it uses a name index when
available, or scans backward through the subtree. Further path steps
can take the selected node directly. Each origin keeps its own
predicate context.

| Three evaluations on the 24,448-person catalog | Before | After | Reduction |
| --- | ---: | ---: | ---: |
| `/site/people/person[last()]/@id` | 6,680,501 | 65,636 | 102× |
| `/descendant::person[last()]/@id` | 7,325,359 | 49,388 | 148× |

Both queries return the same ID as before. Tests also cover an empty
axis result, attributes, and a descendant-or-self axis that selects its
origin.

## Running recursive tree folds in registers

A declared XQuery function can keep its local scalars and recursive
calls in registers. The compiler recognizes a sum of calls to the
same function over named children. It compiles the surrounding
arithmetic, comparisons, branches, and integer attribute casts into
instructions. Each frame keeps a child cursor and an accumulator. The
VM can visit children in order and add each return value without
building a sequence of child results or allocating an evaluator frame
for every expression.

| Three evaluations of the 4,095-element permissions audit | Instructions |
| --- | ---: |
| Ordinary IR | 186,027,474 |
| Scalar register function | 14,087,111 |

The checksum stayed at 2,621,382 and the register function used 13.2×
fewer instructions. Cold compilation changed by less than 0.13% on
the inventory, XMark join, and spreadsheet compiler queries.

`sxml xquery --explain` lists the function's `SumChildren` instruction
and its scalar operations. Regression tests exercise dynamic calls,
declared element and integer types, deep trees, wide integers, and
error propagation. Typed or malformed attribute values that the
inline reader cannot handle use ordinary IR.

## Deduplicating a scan of nested arrays

The register compiler can connect a lookup over several array indexes
to `distinct-values()`. The program reads nested array members directly
and keeps the first occurrence of every value in output order. When
the query also tests membership in an invariant map, the program
performs that lookup only once per distinct value.

The current plan handles stored positive integers up to the size of
the outer array, so it can mark them in a bitset. Mixed types, lazy
values, or results outside that range use ordinary IR.

| Three dependency-graph evaluations | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| Wide graph, 4,095 vertices | 183,642,970 | 77,328,993 | 57.9% |
| Chain, 511 vertices | 51,340,862 | 38,445,734 | 25.1% |

Both graph checksums matched. Tests also cover output ordering, a
sequence within an array member, a decimal equal to an integer, and
an out-of-bounds lookup.

## Sharing the hash index when appending to a map

A large immutable map can keep its ordered entry block and hash
index when a new key is appended. The persistent trees hold the new
entries, while lookups can consult both structures. Older versions
retain their entries and order. Replacing or removing an entry in
the shared block materializes the trees when needed.

The wide graph dropped from 77,328,993 to 56,616,234 instructions
over three evaluations, a 26.8% reduction. The chain changed from
38,445,734 to 38,499,443 instructions. Both checksums matched.
The map tests cover branched snapshots, lookup positions, mutation
of an original entry, and injected allocation failures.

## Merging projected map entries without constructing them

`map:merge(($base, for $key in $keys return map:entry($key, $value)))`
can feed stored atomic keys straight into map assembly when the value
is independent of the key. It keeps existing entries, including their
original key types and order. The program can append a small batch to
the persistent map or build a single hash block for a larger batch.

| Three dependency-graph evaluations | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| Wide graph | 56,616,234 | 34,156,136 | 39.7% |
| Chain | 38,499,443 | 25,840,565 | 32.9% |

Both checksums matched. Tests exercise repeated keys, the merge of
integer and decimal keys, reuse of the base map, and node keys that
need atomization in ordinary IR.

## Marking existing integer keys before a wide scan

When an array scan excludes keys that are already in a map, it can
mark those keys in the bitset it uses for deduplication. The scan
chooses this route when it expects enough lookups to repay reading
the map once. A chain usually keeps individual lookups. A map
containing decimal or other non-integer keys also uses individual
lookups to preserve cross-type equality.

Across three evaluations, the wide graph dropped from 34,156,136 to
27,955,049 instructions, an 18.2% reduction. The chain changed from
25,840,565 to 25,878,512 instructions. Both checksums matched.

## Walking persistent maps in insertion order

`map:keys()`, `map:items()`, and bulk merges can walk the entry tree
with an ordered cursor. Each node is visited once. A shared entry
block is read directly before the cursor enters the tree of later
entries. Sequential traversal is linear in the number of entries.

| Three evaluations, each reading a 20,000-entry map 30 times | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| `map:keys()` | 1,304,197,930 | 1,049,471,302 | 19.5% |
| `map:items()` | 1,439,198,110 | 1,184,471,482 | 17.7% |

These counts include building the map. All results matched, and tests
compare cursor order with indexed lookup across maps and snapshots.

## Running scalar tail recursion as a loop

A declared function can restart its scalar register program when
it calls itself in tail position. The restart reads all new
arguments before assigning any parameter, so a call can swap
arguments or reuse a parameter more than once. Each iteration
reuses the same registers. Arithmetic outside the inline integer
range and operations needing normal error reporting use ordinary IR.

| Three evaluations | Ordinary IR | Scalar register loop | Reduction |
| --- | ---: | ---: | ---: |
| Sum the first 100,000 integers with a tail-recursive function | 1,227,020,862 | 128,414,271 | 9.6× |
| Run Euclid's algorithm for 10,000 input pairs | 1,178,073,827 | 212,503,547 | 5.5× |

Both results matched. Tests also cover argument swaps, Boolean
parameters, wide integer results, and division by zero.

The scalar compiler initializes literal registers when it enters a
frame. A tail restart keeps those registers and moves only arguments.
The register evaluators also keep intermediate integer arithmetic as
native values and create an XDM value at the boundary.

| Three evaluations | Before these changes | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| Tail-recursive integer sum | 128,414,271 | 92,714,253 | 27.8% |
| Euclid's algorithm | 212,503,547 | 194,370,377 | 8.5% |
| Recursive XML permissions audit | 13,816,232 | 12,836,480 | 7.1% |
| XPath inventory sum | 7,291,817 | 6,984,674 | 4.2% |

Declared integer and Boolean functions can use the same loop. The
register program checks argument types before restarting and checks
the result when it returns. A failed check returns to ordinary IR for
the original error. For a typed function that sums the first 25,000
integers, three evaluations dropped from 477,272,818 to 27,463,794
instructions, a 17.4× reduction with the same result.

## Inlining scalar helper functions

The scalar compiler can inline small, statically resolved helper
functions into a recursive program. A helper's parameters refer to
the caller's registers, and its local bindings get a separate range.
This keeps a helper call inside the same program while preserving
its argument and result checks.

A typed 30,000-iteration loop with helpers for the next counter and
the accumulated value dropped from 1,200,703,261 to 60,133,716
instructions over three evaluations, a 20× reduction. The result
matched, and tests cover nested helpers and errors at a helper's
return boundary.

## Counting collection projections without building them

`count()`, `exists()`, and `empty()` can read the cardinality of a
collection projection directly. `map:keys()` and `map:entries()` have
one result per entry. `map:items()` and `array:items()` can sum the
stored lengths of the values or members, including concatenations.
If finding the length would force a lazy value, the ordinary
evaluator runs and reports its errors.

| Three evaluations on an existing 20,000-entry map | Before | After | Reduction |
| --- | ---: | ---: | ---: |
| `count(map:keys(.))` | 8,385,695 | 14,671 | 572× |
| `count(map:items(.))` with two values per entry | 32,461,270 | 9,764,785 | 70% fewer |

Both counts matched. The comparison harness uses its
`xquery-context` mode to build the map outside the counted region.

## Resolving functions in large XQuery modules

The XQuery compiler now keeps the name ordering it builds to detect
duplicate declarations. It uses that ordering to resolve a call by
expanded name and arity. Update analysis can also find a declaration
by its range of IR function numbers without scanning the module.

Three fresh compiles of a generated module with 4,096 functions fell
from 3,672,122,316 instructions to 3,424,361,791 with indexed names,
then to 3,124,018,528 with indexed update analysis. The combined
reduction was 14.9%. The book's XQuery compiler stayed at about
99.5 million. The generated module evaluated to 8,394,752, and tests
cover overloaded functions and optional parameters.

## Reducing fewer hidden symbols during parsing

The XQuery grammar now inlines selected hidden operator, type-test,
and name choices. Tree-sitter can reach the same named syntax tree
with fewer reductions and temporary subtrees. The grammar keeps
several intermediate expression levels to contain parser table size.

| Three fresh-processor compiles | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| Book's XQuery spreadsheet compiler | 99,482,096 | 65,823,111 | 33.8% |
| XMark join query | 4,157,932 | 3,124,731 | 24.8% |
| Generated module with 4,096 functions | 3,124,018,528 | 1,986,886,025 | 36.4% |

The native parser's code and data grew from 2,807,502 to 3,008,099
bytes. The experiment that inlined all the tested choices used
3,365,860 bytes and compiled the book query in 54,143,150
instructions. All 124 XQuery grammar corpus cases passed with the
selected rule set.

## Keeping fold callbacks in registers

`fold-left` can run an eligible two-argument inline function with a
single register frame for the whole fold. The frame keeps its constants
and carries the accumulator across callbacks as an unboxed integer or
boolean. The evaluator boxes the final value once.

One native CLI evaluation of an integer recurrence over 100,000
items went from 516,910,759 to 44,411,274 instructions, an 11.6×
reduction. Both runs returned 455,000. The evaluator can replay the
ordinary fold on a type mismatch or arithmetic overflow because the
register plan only reads stored items and executes pure operations.
The ordinary evaluator reports errors and handles wider integers,
closures that capture variables, and lazy input.

The book's workbook compiler uses a fold to decode spreadsheet column
letters. Its full evaluation dropped from 3,166,099,509 to
3,132,715,237 instructions. The generated 683,706-byte program XML
matched byte for byte.

## Running register plans in the CLI

The CLI allows much longer evaluations than the API's default budget.
Plans now get a bounded work allowance in both configurations. An
explicit finite budget other than the default continues to count
ordinary IR steps, including steps in regions a plan could handle.

| One native CLI evaluation | Before | After |
| --- | ---: | ---: |
| Sum of a projected 300,001-item integer range | 605,476,385 | 5,939 |
| Last person in a 24,448-person catalog | 2,707,523 | 283,867 |
| 30,000 tail iterations with two scalar helpers | 393,431,026 | 19,894,084 |

Each query returned exactly the same result. Callgrind counted
evaluation instructions after compiling the query and loading its
context document where applicable.

## Carrying node type facts through a path

An exact-name XML path records the name and node kind shared by every
node in its packed result. A later `instance of` or `treat as` can
check that fact and the length without visiting any of the nodes.
Schema annotations, nested document tests, and wildcard name tests
still use the full matcher. Simple tests on a single arena node read
its kind and name directly. Coercion can reuse that result.

| One native CLI evaluation | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| Select 24,448 people and check four sequence types | 14,808,607 | 2,727,894 | 81.6% |
| Book's workbook compiler | 3,133,004,954 | 3,037,379,144 | 3.1% |

Both runs of each query returned identical output. The counts exclude
query compilation and serialization.

## Sharing the text of overlapping subtrees

Every XML subtree has a contiguous string value in the concatenation
of the document's text nodes in preorder. An arena can build that
concatenation once and store each node's prefix offset. Later reads
can locate a subtree's bytes by subtracting two offsets. Flat
values already borrow their bytes directly from the arena. The
index is built only when enough reads overlap to repay the
scan, and its size is bounded.

`string()` now delivers a node's string value directly.
`string-length()` reads the Unicode length already stored in
an `xs:string` or `xs:untypedAtomic` value. Both changes
apply whether or not the underlying tree has an index.

| One native CLI evaluation | Before | After |
| --- | ---: | ---: |
| Sum of 4,096 nested XML string lengths | 12,937,734,028 | 531,122,441 |
| Book's workbook compiler | 3,037,379,144 | 3,006,745,610 |

The nested result was 16,781,312 in both runs. The index by
itself took the nested query to 1,569,980,651 instructions.
The test includes non-ASCII text, comments and attributes.
The workbook compiler produced identical XML.

### Reading the length directly

The register plan for `string-length(string($node))` can read a
Unicode codepoint count from the same arena index. Before the
index is ready, it counts text directly from arena records. The
plan runs inside a fused map body as well as through the ordinary
evaluator. It falls back when the input needs general XDM coercion
or the arena text cannot be checked directly.

The nested query fell further to 10,950,195 native instructions
and still returned 16,781,312. That is 48.5× fewer instructions
than with the string-value index and string copies, and about
1,182× fewer than the original nested walks. The index uses
eight bytes of offsets per stored node plus the shared text.

## Linear search for long codepoint substrings

Codepoint substring functions use Crochemore and Perrin's Two-Way
algorithm when both the pattern and the search span are long. It
uses the pattern's period to avoid comparing overlapping parts
again. The search runs in either direction, so the functions
that find the last match use the same algorithm. It uses constant
scratch space and leaves the other collations' matching rules in place.

In an XQuery that searched 262,144 repeated characters for an
8,193-character pattern, the two collation calls dropped from
286,464,742 to 6,269,498 native instructions. The full evaluation,
including reading the input and returning the last match's suffix,
dropped from 333,067,927 to 52,872,683. Both versions returned
the same no-match Boolean and the same suffix, `-tail`.

## Searching XML text without creating strings

With the codepoint collation and a short literal pattern, the evaluator
can execute `contains(string($node), $pattern)` on arena text. A
Knuth–Morris–Pratt matcher carries its state across text nodes, so a
match can cross markup and still excludes comments and attributes from
the string value. A different collation, a longer or computed pattern,
or an argument needing general coercion uses the original IR.

| One native CLI evaluation | Before | After |
| --- | ---: | ---: |
| Count XMark items whose description contains `gold` | 35,072,533 | 15,747,500 |
| Search for absent text in 4,096 overlapping XML subtrees | 1,313,782,598 | 387,059,387 |

Both versions returned 55 for XMark and 0 for the missing text.

### Sharing match positions across subtrees

When enough scans repeat one literal pattern, the arena searches
the shared text once in reverse. At each preorder boundary it
records where the next match ends. A subtree contains the pattern
if that match ends inside its text range. The index holds one
pattern per tree and adds four bytes per stored node.

The overlapping-subtree query fell from 387,059,387 to 10,123,057
instructions with the match index. The XMark query used 15,742,237,
roughly the same as the direct search. Both results matched.

## Reading flat array members in place

The indexed distinct scan can borrow the member span of a flat
array or a contiguous slice. A singleton member goes straight to
the register scan, and a stored multi-item member keeps its cursor.
The same program handles persistent array branches through their
regular member access.

Three wide dependency-graph evaluations fell from 27,796,456 to
22,048,744 instructions. The chain fell from 25,876,799 to
25,505,693. Both graph checksums matched. The chain still spends
about 43% of its instructions extending the persistent visited map.

## Reusing a map after its last read

An append plan can take the base map out of a frame that is about
to return when the rest of the IR does not read that slot. The
runtime verifies that the map has one owner and that the complete
batch is ready before it updates the map. Shared maps and earlier
snapshots keep the persistent update path and their insertion order.

Three chain-graph evaluations fell from 25,505,693 to 16,192,751
instructions. The wide graph moved from 22,048,744 to 21,952,137.
The graph checksums and a test that retains the caller's original
map agreed with the previous evaluator.

## Growing private hash blocks in place

Map assembly can keep spare capacity in a private, ordered hash
block. It appends into that capacity and grows the block
geometrically when it fills. The hash index still keeps the first
key and the insertion order. Changes to a shared map still use the
persistent representations.

| Three native evaluations | Before | After |
| --- | ---: | ---: |
| Build and read a 10,000-entry map | 243,040,577 | 67,828,812 |
| Chain dependency graph | 16,192,751 | 10,652,939 |
| Wide dependency graph | 21,952,137 | 21,553,748 |

All outputs matched. The map result had 10,000 entries and a key
sum of 50,005,000.

Larger stored batches can use the same ownership transfer. The
plan validates every key before taking the map, then reads the
stored sequence again so the check uses bounded scratch space.
That brought the wide graph to 17,041,689 instructions. The chain
stayed at about 10.66 million, with both checksums unchanged.

## Running scalar `for-each` callbacks in registers

`for-each` can reuse a register frame for an inline function
that accepts stored scalar values and emits one integer or
Boolean per item. A two-argument callback receives its position
directly in a register. Prefix demand and lazy inputs keep the
resumable evaluator, and a wider or unsupported value replays
the ordinary callback sequence.

One native CLI evaluation mapping and summing 100,000 items
fell from 452,009,496 to 155,209,993 instructions. Both runs
returned 41,428,614,284. The scalar fold stayed at 44.4 million.

## Reusing atomic type information across consumers

The first consumer that needs the type of a stored vector records
whether all entries are atomic and whether they share the same
type annotation. Later coercions and type checks can use that
summary and the stored length. If the elements are all inline
`xs:integer` values, numeric reducers can read the payloads
directly. A sum that exceeds the inline integer range replays the
ordinary arbitrary-precision reduction.

| One native evaluation of the same 100,000-item query | Instructions |
| --- | ---: |
| Reused callback frame | 155,209,993 |
| With atomic type summaries | 115,308,988 |
| With direct integer reduction | 55,709,526 |

All three returned 41,428,614,284. The summary also serves
ordinary XPath and XQuery vectors produced outside `for-each`.

## Dispatching integer callbacks in blocks

A straight-line callback on stored integers can run each
register instruction across 32 items before dispatching the
next instruction. This pays for opcode dispatch once per block,
keeps values unboxed within the block, and still checks each
operation for overflow or division by zero. If a check fails,
the ordinary evaluator runs the original callback in item order.

On the same query, block execution brought the native
instruction count from 55,709,526 to 16,222,285 with the same
result. The shared checked multiplication also reduced the
100,000-step scalar fold from 44,411,354 to 39,711,354
instructions, with its result unchanged.

## Keeping short static calls on the task stack

Calls of known IR functions with up to three arguments keep
their owned arguments in existing task storage until the callee
takes them. Frame creation zeroes the slots together, and frame
release skips values that own neither cells nor trees.

| One native CLI evaluation | Before | After |
| --- | ---: | ---: |
| 100,001 tail calls with a string argument | 806,696,255 | 769,095,486 |
| Book's workbook compiler | 3,005,530,721 | 2,932,738,166 |

The tail query returned the same string and the workbook XML
matched byte for byte.

## Storing integer results without boxing

The block evaluator writes its result into a packed vector of
64-bit integers. The vector carries its exact XDM type and
length, and creates ordinary XDM items on demand for consumers
that need them. Another integer block and the numeric reducers
can read the same buffer directly.

One evaluation of the 100,000-item map-and-sum query used
6,547,954 instructions, down from 16,222,285 with boxed results
and 452,009,496 before the callback work. All runs returned
41,428,614,284.

## Promoting large private maps before publishing them

When a private assembly reaches the flat block limit, it
converts all of its entries into the persistent trees once.
Later replacements and removals can then update only their
paths. The QT4 case that builds 421,875 distinct string keys
and edits each in turn passes within the existing 512 MiB
test budget.

## Sharing flat maps across small edits

Replacing or removing an existing key in a large flat map
can preserve the underlying hash block and store the edit by
its entry position. The original and edited values share the
index. Lookups, entry positions, and iteration account for the
edits. A version can hold up to eight distinct changes before
it graduates to persistent trees.

One native evaluation made 200 replacements and 200 removals
against a shared 10,000-entry map. It fell from 8,721,690,101 to
71,941,863 instructions. Both runs returned the same value
checksum, the same 200 successful removals, and the original
value for key 1.

## Building maps from integer register blocks

`map:build` can use the same integer projection as `for-each`
for both the key and the value. It reserves an ordered hash
block once, inserts the pairs in input order, and combines
duplicates using the ordinary assembly rules. A callback that
exceeds the integer range falls back to the ordinary evaluator.

| One native CLI evaluation | Before | After |
| --- | ---: | ---: |
| Build and read a 10,000-entry map with the default projections | 12,692,683 | 8,318,393 |
| Project 10,000 key/value pairs with callbacks and combine duplicate keys | 73,257,678 | 8,758,865 |

The callback workload produced 9,973 distinct keys and the
same combined values. The default workload also matched.

## Reducing concatenated integer ranges by their parts

A sequence may join ranges, vectors, and individual items.
The type checker can use each stored part's type instead of
asking for its items. `min` and `max` read range endpoints.
`sum` and `avg` group each range when a bound proves that the
ordinary intermediate sums fit inline. Mixed types, wide sums,
and lazy producers continue through the ordinary evaluator.

One CLI evaluation computed all four aggregates over 600,002
integers in four parts. It used 30,488 native instructions,
down from 2,327,439,373. Both evaluations returned the same sum,
extrema, and average check.

## Keeping closure captures in registers

An inline callback can carry a small set of captured integers
and Booleans. The evaluator checks them once when it enters the
callback loop. Integer blocks load captures into constant
columns, and the scalar interpreter keeps their original
values and types across items.

A `for-each` callback using an offset passed to its enclosing
function fell from 433,011,602 to 5,593,259 native instructions
over 100,000 items. Both runs returned 49,950,000.

## Selecting by a Boolean register column

A straight-line `filter` predicate can evaluate a block of
stored integers and use its Boolean result column to select
the original values in order. Prefix queries and lazy inputs
continue through the resumable filter.

Filtering 100,000 integers and checking their count and sum
fell from 344,078,226 to 9,135,492 native instructions.
Both runs selected 20,060 items with a sum of 1,002,510,588.

## Short-circuiting Boolean blocks

`some` and `every` can use the same Boolean columns. They
stop after a block contains a decisive result and allocate
no output sequence. When a lane fails a checked operation,
the ordinary evaluator makes the decision in item order.
That preserves an early answer before a later error.

One evaluation of an `every` that checked 100,000 items and
a `some` with a late match fell from 671,016,017 to 6,721,162
native instructions. Both calls still returned `true()`.

## Compiling XPath maps and XQuery loops into blocks

The evaluator can compile a small arithmetic body of `!` or
`for` once when it sees a long stored integer input. The
compiler assigns registers to the values used in the loop,
independent of the size of the surrounding function. The
engine uses the same blocks as `for-each`, with the input
value and optional position available in each lane.

One CLI evaluation ran both forms over 100,000 items each.
It fell from 314,322,027 to 13,227,756 native instructions
with equal sums. Prefix demand, wider integers, and other
body shapes keep the existing evaluator.

## Using the same blocks for predicates and quantified expressions

Boolean XPath predicates and the `some` and `every` expressions
now share the loop compiler and the block evaluator. A
predicate that returns an integer is still positional, and the
ordinary evaluator keeps that interpretation.

Filtering 100,000 inputs and evaluating a quantified expression
with a late match took 13,619,860 native instructions, down
from 703,770,497. The count, sum, and Boolean answer matched.

## Comparing scalar and XML text values in place

Under the codepoint collation, singleton integers and Booleans
can compare their stored values. Comparisons of strings and
flat untyped XML nodes can borrow the node's text for the
duration of the comparison. Other collations and typed nodes
continue through the normal atomization and comparison rules.

| One native CLI evaluation | Before | After |
| --- | ---: | ---: |
| Compare attributes in a 24,448-person catalog | 135,939,987 | 79,172,380 |
| Evaluate the book's workbook compiler | 2,937,464,282 | 2,908,347,500 |
| Evaluate the C compiler pipeline on preprocessed `memory.c` | 738,851,515 | 733,920,839 |

The catalog count, generated workbook XML, and generated LLVM
IR matched. The C measurement starts after the main query is
compiled and reads the same preprocessed C input in each run.

## Propagating prefix demand in lexical order

The demand pass visits the body of a LET before the expression
that supplies the variable. The body contains the variable's
reads, so that traversal can pass the required prefix to the
producer on one walk after recording the fixed consumers.

Three cold compiles of an XPath with 1,200 child steps fell
from 102,725,968 to 95,782,637 native instructions. Compiling
the book's XQuery compiler fell from 65,888,280 to 65,304,402.
An ordered path test checks that taking its first result
leaves a later predicate error unread.

## Finding the boundaries of an integer predicate

For arithmetic that is linear in the input and its position,
the scalar evaluator checks the endpoint of each intermediate
register at both ends of the range. If each fits, the predicate
can find its boundaries by binary search. A filter returns up
to two ranges in the input's order, and a quantifier can answer
from the lengths of those ranges.

One evaluation applied three predicates to a million integers
each. Instruction count fell from 223,166,733 with blocks to
33,837 with the boundary calculation. The filtered sum,
`every` result, and descending filter count matched.

Boundary checks use their own work allowance, and the same
plan handles general comparisons such as `<=` and `=` when
both sides are singleton integers. A billion-item query
with two filters and two quantifiers returned
`300000000 true true 1` in 28,063 native instructions.

## Keeping linear transformations as integer sequences

A projection with a proved linear result can store the first value,
the stride, and the number of items. Each intermediate register must
fit in a signed 64-bit integer over the entire input. Slicing, indexing,
reversing, and numeric aggregates can then use the compact sequence
directly. A later projection or predicate can build on the same proof.

The benchmark projects 100,000 integers twice, then reads the count,
a value by position, both extrema, and the sum. It took 25,210 native
instructions, down from 12,411,326 with packed integer blocks. All five
results matched.

A proved projection uses a budget proportional to the scalar program.
Increasing the input from 100,000 to a billion items took 25,214 native
instructions for the same operations, including a sum of
`4000000011000000000`. Packed blocks still use a budget based on the
number of items they visit.

`fn:slice` can keep the same representation when it samples every
fourth item or reverses the sampling order. Taking every fourth item
backward from a million integers, scaling the sample, and computing
five results took 21,427 instructions, down from 59,630,173.

## Clearing only frame slots a function wrote

The VM keeps direct indexing for frame reads. A bitset records which
slots were written, and frame teardown clears those slots for reuse.
Calls with many slots reserved for branches or loop bodies avoid
clearing all of that storage on entry and scanning it on return.

| One native CLI evaluation | Before | After |
| --- | ---: | ---: |
| Evaluate the book's workbook compiler | 2,908,543,579 | 2,660,002,318 |
| Evaluate the C compiler pipeline on preprocessed `memory.c` | 733,955,833 | 703,391,031 |

The workbook XML and LLVM IR matched byte for byte.

## Solving modular equality predicates

When a predicate tests a linear integer expression modulo a constant,
the evaluator can solve for the first matching position and the stride
between matches. The extended Euclidean algorithm also detects a
remainder that cannot occur. Negative remainders keep XPath's rule
that a nonzero remainder has the dividend's sign.

A million-item filter and a quantified expression over the same
input went from 148,130,737 to 23,061 native instructions. The filtered
count, a value by position, both extrema, the sum, and the quantifier
result matched. A differential check matched the prior evaluator
on 300 seeded inputs with mixed signs, strides, and orders.

## Sorting stored integers by byte

With the default key, `fn:sort` can use the type of an integer sequence
to choose its sort. Already ordered inputs can be returned directly.
A descending progression can be reversed without visiting its items.
For unsorted vectors of inline `xs:integer` values, a stable radix
sort handles the significant bytes of the observed key range.

Generating and sorting 100,000 signed integers took 9,855,808 native
instructions, down from 363,373,739. The complete sorted output matched
byte for byte. Tests also exercise both ends of the signed 64-bit
domain and a separate explicit key function.

The same sorter can permute items by integer keys after the query has
evaluated those keys. It processes key columns from least to most
significant and keeps the input order of ties. This applies to
`fn:sort` with a key function and to XQuery and XSLT sorting.

A query ordering 24,448 XML records by two integer attributes,
one descending and one ascending, fell from 506,834,432 to
415,064,065 instructions. The full ordered list of IDs matched.

## Counting named ancestors from subtree endpoints

Repeated ancestor counts used to walk and sort a chain for every
origin. The query compiler now lets an exact-name ancestor axis and its
count run together. After enough parent links have been traversed, the
tree records sorted openings and closings for each element name.
The count at a position is the number of matching elements that have
opened and are still in scope. The same index handles nested elements,
siblings, attributes, and `ancestor-or-self`.

On a tree with 1,040 nested elements and additional leaf siblings,
four counts took 4,276,063 native instructions, down from
1,391,935,733. The results matched, including a count of ancestors
from attribute nodes and a name that never occurs.

Wildcard ancestor counts can read the element depth directly. A bit
records whether the parent chain also reaches a document node, so
`ancestor::*` and `ancestor::node()` keep their respective counts.
The depth table is built on demand in document order, one parent
lookup per node.

Four wildcard counts on the same tree fell from 2,011,916,651 to
3,398,584 native instructions. All results matched.

## Merging equivalent threads in Boolean regex searches

`fn:matches` only needs to find out whether a match exists. An eligible
pattern starts with the ordinary regex engine. If that search exceeds
a linear allowance, a state-set search merges threads that reach
the same instruction and input position. A small transition cache
reuses the work when the same character and state set recur.

Two searches using overlapping alternatives went from 143,937,714
to 161,404 native instructions. The answers remained false and true.
A differential check of 560 seeded inputs matched the ordinary engine.
Capture, replacement, and lookaround keep the original matching rules.

## Binding completed operands in the current VM turn

A plain native call can run in the current expression frame when its
arguments are ready and it needs neither a cursor nor caller focus.
When an operand finishes in place, its LET can bind the value and
advance directly. The evaluator charges the same logical steps and
retains the original call location for errors.

| One native CLI evaluation | Before | After |
| --- | ---: | ---: |
| Evaluate the book's workbook compiler | 2,662,574,600 | 2,605,189,690 |
| Evaluate the C compiler pipeline on preprocessed `memory.c` | 703,787,399 | 689,762,378 |

The generated XML and LLVM IR matched byte for byte.

## Carrying stored integer types across calls

An integer progression proves its item type and cardinality. Passing
it to a parameter declared as `xs:decimal*` can reuse the sequence,
since every item is already an instance of decimal. The same proof
serves `instance of` and `treat as`. Stored cardinality also answers
checks against `item()` without opening the sequence.

A projection, two type tests, a typed function call, and a positional
read over 100,000 items took 19,797 native instructions, down from
39,621,467. The results matched. A billion-item test also checks that
the progression crosses the function boundary without materialization.

## Summing modular integer sequences by quotient

A projection ending in integer modulo can store its linear numerator,
divisor, and length. Indexing, slicing, reversing, and passing the
sequence through a typed parameter preserve that representation.
When the numerator crosses zero, the reducer splits there to keep
XPath's signed remainder.

The sum is the linear numerator sum minus the divisor times a sum of
rounded-down quotients. A Euclidean recurrence computes those quotients
without opening any items. The code uses unsigned arithmetic for the
intermediate terms and proves the final total fits a signed integer.

Projecting and slicing a million items, then reading five results,
fell from 226,294,335 to 28,073 native instructions. A billion-item
projection returned its count, one item, sum, and average in 21,839
instructions. Its sum of `4094999972561` also matched an independent
calculation over one residue cycle.

For extrema, the same floor-sum recurrence counts how many residues
meet a candidate bound. A binary search on that count finds the
minimum or maximum. When the run covers a full residue cycle, its
extrema follow directly from the greatest common divisor.

Four extrema over a million-item projection and a reversed slice
fell from 875,053,533 to 57,013 native instructions. A billion-item
query returned `0 8190` in 13,644 instructions. A differential check
matched the previous evaluator on 420 seeded inputs.

Scalar compilation lowers unary plus to an integer check and unary
minus to checked subtraction from zero. That lets a callback with a
negative literal divisor use the same modular proof. On the
100,000-item callback followed by a reversed slice and aggregates,
evaluation fell from 542,593,122 to 31,487 native instructions.
A negation that needs a wider integer still produces its exact value.

## Sorting single-item XQuery rows directly

When a FLWOR segment carries one variable proved to hold exactly one
item per tuple, the compiler can use that item as the sort row.
The key expressions and the following clauses read the item directly.
Bindings that may contribute an empty sequence still carry their
tuple arrays so the empty row keeps its place.

On the same 24,448-record catalog, removing the one-member arrays
cut evaluation from 398,634,649 to 253,726,560 native instructions.
The ordered IDs matched byte for byte.

## Keeping field helpers inside a register plan

A resolved XQuery helper that returns a named field, or forwards the
same row to another such helper, can use the register plan's field
reader. The compiler verifies the call and parameter type. The
evaluator checks the input rows before relying on those types.
Helpers with extra computation continue through ordinary calls.

An XMark join that reads both keys through helpers went from
17,278,770 to 1,096,567 native instructions. The 764 output rows
matched byte for byte. Tests also exercise typed arguments and
a row with multiple buyers, which uses the ordinary comparison.

## Finding positions in stored integer sequences

For an exact integer target, `fn:index-of` can solve for matching
positions in an arithmetic progression or a modular projection.
It shares the congruence solver used by modular predicates and
returns a compact progression of the matching positions.

Looking for a negative and a positive remainder across a million
items fell from 300,031,998 to 23,614 native instructions. Both sets
of positions matched. A billion-item query found 200 million
matching positions and read the first and last in 29,912 instructions.

A filter or quantifier can pass a stored modular sequence directly
to the congruence solver. A second modulus can also reuse the
numerator when it divides the first modulus or is at least as large.

A filter, two quantifiers, and a second projection over a million
stored remainders fell from 122,688,214 to 29,837 native instructions.
The same calculation over a billion items took 29,842 instructions.
The filter counts, sums, and Boolean results matched.

## Deduplicating a stored integer sequence

A modular sequence repeats after a period determined by its stride and
modulus. On each side of zero, `fn:distinct-values` keeps at most the
first period. It drops the second zero if both parts contain one. This
preserves first-occurrence order using slices of the original sequence.

Deduplicating a million remainders and checking the result with
`sum`, `all-equal`, and `all-different` fell from 1,661,960,751 to
115,622 native instructions. The results matched, and a billion-input
version took the same instruction count.

## Comparing compact integer sequences

An XPath general comparison succeeds if any pair of items satisfies
it. When one operand is a compact integer sequence and the other is
a single integer, equality uses the position solver and ordering uses
the appropriate minimum or maximum. Atomization and timezone checks
can also identify the sequence as all-integer without visiting items.

Ten comparisons over million-item progressions took 40,881 native
instructions, down from 2,354,107,387, with matching results. The
billion-item variant took 34,108 instructions. A differential check
of 360 generated inputs covered both operand orders, all six general
comparisons, and first-occurrence deduplication.

## Reusing an indexed XQuery where result

A filter index narrows an XQuery `where` clause to candidate rows.
The filter evaluates the full condition on those candidates. When
the filter also evaluates every binding leading to the condition
and the return expression reads none of those bindings, the return
can consume the selected rows directly.

A nested XMark join that returns each buyer and item reference went
from 17,455,637 to 16,332,176 native instructions. All 288 records
matched. A closure that captures a binding from the condition still
gets that binding.

## Comparing materialized integer columns

Order comparisons between two integer columns need only their extrema.
Equality can index the smaller column and look up each value from the
larger one. Closely spaced integers use a bitmap. A wider span uses a
radix-sorted copy and binary search. Both paths compare signed 64-bit
integers exactly.

Seven comparisons between two 1,800-item projections and single
integers took 1,076,725 native instructions, down from 1,700,446,147.
On two 150,000-item columns with a dense domain, adding the bitmap
brought three comparisons from 97,104,062 to 29,283,815 instructions.
The results matched in both comparisons.

## Reading XML attributes into integer columns

A compiled loop can read named integer attributes directly from a
stored span of XML nodes. Each block holds the cast values and
intermediate results in integer registers. A projection returns a
packed integer column. A filter keeps the original node numbers,
so following paths and identity tests still refer to the same XML.

On the 24,448-row catalog, a two-attribute projection, a filter,
and a quantified comparison went from 451,069,042 to 51,387,064
native instructions. Counts, sums, selected IDs, and the Boolean
result matched. Schema-typed or invalid values use the ordinary
cast, and a failed block replays the original evaluation order.

## Evaluating different branches within an integer block

Each forward branch divides the current block into two sets of rows.
An instruction runs only for the rows that reach it. At a merge,
the compiler's type check uses the facts that hold along both paths.
This keeps casts and arithmetic inside the branches that need them.

A conditional projection and a short-circuit filter over the catalog
went from 275,576,151 to 34,915,347 native instructions. The outputs
matched, including the selected row IDs. The straight-line catalog
control used 3% more instructions. A test with invalid values in
untaken branches checks that those values are never cast.

## Reusing attribute offsets between XML rows

A named attribute read remembers where it found the attribute on
the previous row. The next read checks that offset against the
current row's attribute count, name, and type. If the order changes,
it scans the current row and updates the offset. The hint belongs
to one execution of the register program.

The straight-line catalog query fell from 52,904,554 to 36,080,668
native instructions. With 16 unrelated attributes placed before
the two it reads, the same query fell from 102,226,986 to 36,117,372.
Both outputs matched, and the tests include rows with alternating
attribute orders.

## Reading a loop's invariant operands once

A compiled loop can load an already bound integer or Boolean from
its enclosing frame into a register. Every row sees that same value.
On ranges, the arithmetic analysis can use it as a constant. Deferred
values and values that need coercion still use the ordinary evaluator.

The parameterized catalog calculation took 15,703,865 native
instructions, down from 177,980,945. A negative multiplier that
the compiler lifts out of a loop took 19,872 instructions over one
million items, down from 1,299,306,779. The billion-item version
took 19,860. Both million-item outputs matched their baselines.

## Inlining scalar helpers in a register block

An integer or Boolean field calculation can call a small, statically
resolved helper. The compiler binds helper parameters to the current
registers and checks scalar coercions. Temporary registers from the
helper stay separate from invariants and literals initialized before
the loop.

The catalog calculation with nested helpers went from 556,108,755
to 21,144,636 native instructions. A separate check compared every
projected value and selected row ID in order.

## Computing sort keys by column

A loop that returns each stored item unchanged can pass its whole
input through. This preserves packed XML node numbers between a
FLWOR's row stream and its sort. The sort can run a proved integer
key over the whole column, then use the existing stable radix sort.
Keys that need ordinary evaluation are still computed in row order.

Sorting the catalog on two numeric attributes went from 253,775,471
to 116,242,532 native instructions. All 24,448 ordered IDs matched.
Tests cover a sort with one integer and one string key, plus an
invalid cast that must still raise an error.

## Keeping sorted XML rows packed through projection

A sort can carry forward the original node numbers in the new order.
A loop whose body reads one named attribute with `fn:string` can
then build the result strings straight from those rows. It reuses
the verified attribute offset and the ordinary UTF-8 string builder.

The catalog sort and ID projection fell from 116,242,532 to
37,602,005 native instructions. All ordered IDs matched. Tests
cover namespace-qualified attributes, Unicode text, missing
attributes, and a path that restores document order after sorting.

## Following local continuations in the evaluator

The general evaluator follows a completed binding or chosen branch
while it still has the same task on the stack. Each continuation
charges the same evaluation step it charged before. Suspensions and
exhausted step limits still return through the common dispatcher.

The workbook query went from 2,598,574,480 to 2,558,681,870 native
instructions. Evaluating the C experiment on preprocessed `memory.c`
went from 686,468,126 to 676,878,331. The generated outputs matched
byte for byte.

## Reusing type checks across bindings and calls

The compiler can prove that a coercion preserves its input when a
unique binding, declared parameter or result type, or loop input
already establishes the required type and cardinality. It leaves
coercions in place if matching values can still be converted.

The typed catalog query went from 129,223,202 to 122,744,488
native instructions. The workbook query went from 2,558,681,870
to 2,520,553,004, and the C experiment query from 676,878,331 to
669,972,712. Outputs matched. Compiling the workbook query took
0.16% more native instructions.

## Running ordinary scalar calls in registers

Small named functions with scalar bodies can use the register evaluator
when called from ordinary XQuery, including from XML constructors.
The call checks the argument representation before entering that plan.
If an integer operation exceeds the inline range or a cast needs a
diagnostic, the ordinary function body evaluates it.

Constructing an XML report of 24,448 catalog rows with a scalar scoring
function went from 452,438,763 to 315,958,582 native instructions. The
reports matched byte for byte.

## Searching integer subsequences

The default subsequence functions can compare exact integers directly
when their inputs are stored as integer columns or progressions.
For a plain progression, the first value determines the possible
starting position. When both sequences have constant strides, comparing
those strides can settle the entire match. For a general integer column,
`contains-subsequence` reuses already matched portions of the pattern
with the Knuth–Morris–Pratt algorithm.

Searching an 8,000-item column for a 513-item pattern with a repeated
prefix went from 6,896,983,260 to 713,416 native instructions. Both
versions returned the same three Boolean results. The tests also include
a billion-item progression whose starting, ending, and contained
subsequences can be checked without materializing the progression.

## Comparing stored integer sequences

Deep equality can compare progressions by their endpoints. For modular
progressions it checks the residue and stride, then verifies that the
numerators stay on the same side of zero at the same positions.
Ordered comparisons of exact integer columns can compare the stored
values directly. A user-supplied equality function keeps its ordinary
per-item calls.

| One evaluation, 200,000 items per input | Before | After |
| --- | ---: | ---: |
| Equal modular progressions with different formulas | 82,417,791 | 17,497 |
| Equal materialized integer columns | 95,930,504 | 19,930,161 |

Both results matched the previous evaluator. A pair of billion-item
progressions also passed directly and as values in nested maps. The
earlier scalar call change left the workbook evaluation at 2,520,553,004
instructions and brought the C experiment query to 665,757,402, with
identical outputs in both cases.

## Copying element subtrees as stored records

The built-in tree stores each complete subtree in a contiguous sequence
of node numbers. For compatible trees, the builder copies the stored
records, offsets their internal links, and attaches the copied root.
Text belongs to the new tree and copied nodes have fresh identities.
The event builder still handles namespace fixup, source locations, and
builders with tree limits.

| One query evaluation | Before | After |
| --- | ---: | ---: |
| Copy 12,000 records from an already loaded document | 105,448,407 | 26,320,406 |
| Generate and copy the same records in one query | 442,358,695 | 363,230,694 |
| Workbook compiler query | 2,520,553,004 | 2,431,902,055 |
| C experiment query on preprocessed `memory.c` | 665,757,402 | 651,125,190 |

All four outputs matched byte for byte. To reproduce the first row,
run `generate-copy-records.xq` to make the input document, then run
`copy-records.xq` with that document as the context item. Count native
instructions in query evaluation, excluding input parsing and output
serialization.

The same copy now handles namespaces when the stored binding lists
match the scopes the event builder would produce. It preserves
declaration order, prefix overrides, and undeclarations. A subtree
can share the destination parent's binding list when both lists
match, or copy its own list into the destination tree.

For 12,000 namespaced records, evaluation went from 112,115,712 to
29,495,714 native instructions with identical XML. The plain-record
copy fell from 26,320,406 to 25,012,406 by using the source arena's
namespace summary to skip a preflight scan.

## Dispatching named element cases

XQuery can compile a `typeswitch` over named elements into a table
keyed by expanded name. The evaluator reads a stored node's kind and
name once. Cases with several names share a branch, and the first
case still wins when a name appears twice. Other tests and input
representations use the ordinary conditional chain. `xquery --explain`
shows each dispatch table's size.

| One query evaluation | Before | After |
| --- | ---: | ---: |
| A named case near the end of the switch, over 12,000 records | 149,127,310 | 45,315,589 |
| Workbook compiler query | 2,430,470,755 | 2,213,989,137 |
| C experiment query on preprocessed `memory.c` | 650,849,056 | 617,236,618 |

The results matched byte for byte. The workbook query took 21,701,805
native instructions to compile, up from 21,700,299. The record query
runs against the document produced by `generate-copy-records.xq`.

## Writing completed bindings directly to the frame

When a LET operand can finish in the current evaluator turn, its
value can go straight into the binding slot. The frame keeps the
ordinary step charges and the operand's error location. Suspended
operands still deliver through the value slot.

The workbook query went from 2,213,989,137 to 2,172,054,953
instructions. The C experiment query went from 617,236,618 to
606,855,462. Both generated outputs matched.

## Comparing integer sequences without regard to order

With `ordered: false()`, deep equality can sort exact integer columns
by byte and compare the sorted values, including duplicate counts.
Compact modular sequences that span complete cycles can compare the
congruence class and its multiplicity directly. Other inputs retain the
general comparison and its treatment of custom equality functions.

Comparing 4,000 integers with a shuffled copy went from 1,332,105,601
to 1,001,526 native instructions. Both versions returned true. A
180-case comparison with the original evaluator also matched,
including signed, reversed, and shifted modular sequences.

## Comparing untyped XML records directly

Deep equality can prove that two stored subtrees are equal by comparing
their node kinds, expanded names, relative parent links, attributes,
and text. It tries the proof once per node comparison. If the layout
differs, the ordinary comparer still handles cases such as reordered
attributes. Collation, namespace, and user callback options that need
additional work retain that comparer.

Comparing two copies of a 12,000-record XML report went from
155,729,814 to 9,100,465 native instructions. Both versions returned
true. Generate the paired fixture with `duplicate-report.xq`, using
the output of `generate-copy-records.xq` as its context document, then
run `deep-equal-xml-records.xq` against the pair.

## Reducing stored floating-point columns

A homogeneous `xs:float` or `xs:double` column lets `sum`, `avg`,
`min`, and `max` operate on the stored numeric fields. The sum follows
input order and rounds every float addition back to float. Extrema
keep the first value on ties and return the first NaN.

| Create two 100,000-item columns and reduce both | Before | After |
| --- | ---: | ---: |
| Sum and average | 833,727,737 | 572,330,261 |
| Minimum and maximum | 707,129,804 | 575,930,755 |

Both queries produced byte-for-byte identical results. Tests cover
cancellation, negative zero, and infinities.

## Sorting binary floating-point keys by byte

The stable sort for numeric keys can also encode float and double
values as signed integer keys. The encoding keeps NaNs first and
gives both signs of zero the same key so their input order survives.
XQuery can use a floating-point column and a separate integer column
in the same sort. Empty, compound, and other keys keep the generic
comparer.

| One query evaluation over 50,000 values | Before | After |
| --- | ---: | ---: |
| Sort floating-point values and sum the result | 423,091,983 | 207,134,672 |
| Stable FLWOR sort by a floating key and integer position | 1,081,031,797 | 822,401,956 |

The values and the complete row-order output matched byte for byte.

## Keeping wildcard axis results as node numbers

Child, attribute, and descendant wildcards over a completed XML arena
can return a span of node numbers. The span certifies the node kind
even when the names differ, so `element()*` and `attribute()*` can check
the type from the span and its length. Namespaced wildcard tests,
schema-aware tests, and JSON nodes keep their ordinary semantics.

Counting child, attribute, and descendant selections with type checks
over the XMark auction document went from 35,457,726 to 18,543,159
native instructions. Both versions returned `3834 389 16932`.

## Counting descendants from preorder intervals

A descendant count can consume the tree's preorder interval directly.
Named counts use the element-name index when available. After repeated
wildcard scans, the arena builds a compact index with two bit masks
and prefix counts for each 64 nodes. The difference between the two
endpoint counts gives the answer. The same index distinguishes
elements from all descendant content and excludes attributes.

Summing three descendant counts over a 4,500-element chain went from
3,875,146,605 to 13,381,854 native instructions. Both versions returned
the same counts. The measurement includes building the indexes.
Generate the fixture with `generate-descendant-chain.xq` and the text
serialization method, then use it as the context document for
`count-descendant-intervals.xq`.

## Indexing XML ID attributes

A cold arena can scan for an ID attribute directly. After enough probes
to justify the setup, it sorts the stored ID attribute numbers by value.
Later lookups binary-search those numbers. Equal IDs keep document
order, so the first matching element still wins. Schema-typed elements
with the ID property and other tree implementations use the ordinary
search.

Following 1,500 links with `fn:id` in the 12,000-vertex XML graph went
from 10,568,981,899 to 73,968,711 native instructions. Both runs found
all 1,500 targets. The measured region includes the cold scans and
index construction. Generate the input with `generate-xml-id-graph.xq`
and use it as the context document for `lookup-xml-id-edges.xq`.

## Appending to persistent arrays in bounded chunks

An array can hold a short tail beside its balanced tree. Appending
copies the tail and retains the tree. A full tail joins the tree as a
single leaf. Earlier arrays keep their own tails. Edits that split the
array continue to use the existing tree operations.

| Tail capacity | 50,000 sequence members | 16,000 XML node members |
| --- | ---: | ---: |
| Previous implementation | 749,670,973 | 410,492,002 |
| 8 | 379,809,123 | 294,815,435 |
| 16 | 365,404,211 | 291,586,301 |
| 32 | 373,749,558 | 296,361,492 |
| 64 | 409,584,266 | 311,963,794 |

The 16-member tail used the fewest instructions on both fixtures.
It brought the workbook query from 2,140,447,808 to 2,130,610,852.
The C experiment query stayed at about 601.7 million. All outputs
matched byte for byte.

## Returning a stored map or array member directly

When a lookup selects one stored member, the evaluator can retain
the existing value. A compact range stays a range. Deferred values
still run before the lookup returns, and multiple keys keep the
ordinary concatenation order.

| One query evaluation | Before | After |
| --- | ---: | ---: |
| Project two numeric fields from 40,000 maps | 275,274,241 | 206,154,085 |
| Look up and count two 800,000-item ranges | 201,350,963 | 12,743 |
| Workbook compiler query | 2,130,610,852 | 2,100,444,753 |
| C experiment query on preprocessed `memory.c` | 601,683,255 | 592,814,600 |

All four results matched byte for byte.

## Sharing the storage of joined arrays

Joining large arrays links their existing branches and leaves. Adjacent
small operands collect into one flat block. Splitting an array into
single-member arrays reads each member directly.

Creating a 120,000-member array and joining three copies with small
arrays between them went from 70,514,599 to 15,028,692 native
instructions. The result kept all 360,002 members and the same order.

## Keeping singleton array members in their original storage

`array { E }` makes one singleton member per item of `E`. When an
integer range or progression, an atomic vector, or an arena node span
already stores those items, an array leaf can hold that sequence directly.
Slicing and editing the array share the unaffected portions. Reading
`array:items` or `array:flatten` from a single stored leaf or slice
returns the corresponding sequence, and a cardinality plan can read its
length without visiting the members.

Building an 800,000-member array from an integer progression, slicing and
joining it, then reading individual members, a count, and a sum took
337,977,495 native instructions before and 32,007 after. Both runs
produced the same output. A native regression also checks a billion-member
range through `array:flatten` and reads its last two members through a slice.

## Fusing wildcard XML paths

The physical path evaluator can run child and attribute wildcard steps
in the same cursor as named steps. It preserves node identity and
document order and materializes only the final selection. For
`*[last()]` and `@*[last()]`, it walks backward from the stored axis
endpoint and stops at the first node of the requested kind.

| XMark query | Before | After |
| --- | ---: | ---: |
| Combined wildcard paths, counts and positions | 724,060 | 645,785 |
| Last person via a wildcard child step | 164,167 | 84,623 |

The outputs matched byte for byte. The tests also cover wildcard results
with mixed names, trailing comments, node identity, and type checks.

## Reading stored runs through array edits

A consumer can read the rest of an array leaf in one operation. The
cardinality plan adds the length of a stored run directly. `array:items`
and `array:flatten` share each already evaluated run, even when an edit
or join puts ordinary members between runs. Ordinary members still
evaluate in order, and flattening still opens nested arrays.

Editing an 800,000-member array, joining it with the original, and
reading counts and selected positions from both the joined and nested
forms went from 908,894,556 to 67,670 native instructions with identical
output. The large native test also joins two billion-member spans and
checks positions across the join and inside the flattened result.

## Evaluating a size-dependent predicate once

The context sequence length stays the same as a filter moves through
its items. The compiler marks short scalar predicates that read this
length and have no dependency on an individual item or its position.
After counting the input, the evaluator runs the predicate once and
uses the existing constant predicate path. An empty input skips the
predicate; arithmetic errors on nonempty input still propagate.

Changing the previous array fixture to select its final items with
`[last() + 1 - 1]` took 5,353,683,753 native instructions before this
change and 71,299 after. The outputs matched. The same mechanism covers
`[last() - 1]`, `[last() idiv 2]`, and Boolean tests on the length.

## Avoiding transient evaluator tasks

A simple operand that writes directly into a local binding now creates
an operand task only if it needs to suspend or report an error.
Finishing an expression skips cleanup calls for loop state and cursors
that were never allocated. The evaluator keeps the usual instruction
charges and error locations.

| Query | Before | After |
| --- | ---: | ---: |
| Workbook compiler | 2,081,924,965 | 2,054,146,805 |
| C experiment on preprocessed `memory.c` | 592,914,215 | 585,359,074 |

Both generated outputs matched byte for byte.

## XMark comparison with BaseX 13.1

Each row counts three evaluations of a compiled query against the same
loaded document. SXML creates a new dynamic context for each evaluation.
BaseX uses three prepared query processors with fresh path caches.
Parsing, compilation and output serialization are outside the counts.
All four reports matched byte for byte.

| XMark query | SXML | BaseX |
| --- | ---: | ---: |
| Person ID lookup | 4,271,493 | 2,792,978 |
| Auction extraction by price | 1,275,997 | 7,329,200 |
| Group items by location | 2,450,463 | 16,474,951 |
| Join people to purchases | 3,025,427 | 24,445,502 |

In this checkpoint SXML built its attribute index during the measured lookups. With an
already built index, the SXML lookup used 60,880 instructions. With
BaseX reusing a query processor and its path cache, it used 68,480.

## Sharing the prefix of a growing XDM sequence

Repeatedly concatenating a stored sequence used to copy its whole list
of parts. A long binary concatenation can now use the persistent array
tree as a sequence of singleton members. It stores small appends in
a bounded tail and shares unchanged branches on larger joins. Count
reads the root's size. Indexed access descends by subtree size.
Concatenations with deferred producers keep the existing evaluation
path and order.

| Sequence construction and reading | Before | After |
| --- | ---: | ---: |
| 8,000 singleton appends in a fold | 1,355,372,696 | 57,282,116 |
| 3,000 three-item range appends in a fold | 266,314,765 | 53,403,336 |

Both tests count and sum the result and check indexed items. Their
outputs matched byte for byte. The workbook and C experiment queries
also matched, with less than 0.04% additional native instructions each.

## Indexing the child axis used by a lookup

An equality lookup can index the matching attribute only on the named
children of the requested parent. The index belongs to the loaded
tree, so subsequent values can use the same table. It stores preorder
numbers and resolves duplicates in document order. Typed attributes
that need XPath coercion still go through ordinary evaluation.

| First evaluation on an already parsed tree | Before | After |
| --- | ---: | ---: |
| XMark ID lookup, 764 people | 1,870,059 | 230,152 |
| Scaled ID lookup, 24,448 people | 57,788,472 | 4,240,419 |

Both results matched byte for byte. A separate fixture found all 6,000
matching children with the expected order and identities.

## Merging packed XML node sets

Set operators can merge ordered node numbers from the same arena
directly. A positional slice retains the ordering proof of its source.
The result stays packed and retains the original node identities.
An operator with an empty operand or two views of the same span can
return an existing sequence when the set operation permits it.

Union, intersection and difference on overlapping selections from
24,448 people took 49,618,256 native instructions before and 4,605,675
after. The results matched in counts, order and node identity.

When operands have very different sizes, intersection can search the
larger span from the position of its previous match. Exponentially
spaced probes bound each search before binary search finishes it.
Difference can use the same approach when its left operand is small.
Disjoint spans can answer intersection or difference from their endpoints.

Checking 301 selected nodes against the 24,448-node span went from
188,985,524 to 4,534,543 native instructions with the same result.

## Reusing call information across a fold

The compiler records when every formal parameter is `item()*`.
Calling an IR closure with that original signature can use the supplied
arguments directly. Declared argument types still use the ordinary
coercion path. A fold also remembers when the callback's structure
rules out the existing early-exit check.

The 8,000-append fold went from 57,281,053 to 50,849,440 native
instructions with identical output. Compiling the workbook query
used 833 additional instructions, from 21,701,750 to 21,702,583.

## Testing a profile-guided native build

Profiles of fresh query compilation put most instructions in
Tree-sitter parsing and traversal. A separate GCC 14.2 Release
experiment trained on the workbook and C experiment queries, four
XMark reports, an XPath query, an XSLT transformation, and stored
sequence and array examples.

| Measured operation | GCC Release | With profile-guided optimization |
| --- | ---: | ---: |
| Compile the workbook query | 22,300,951 | 20,264,875 |
| Evaluate the workbook query | 2,101,741,956 | 1,905,930,529 |
| Compile the C experiment query | 292,651,737 | 264,914,449 |
| Evaluate the C experiment query | 596,353,920 | 549,055,514 |
| Evaluate the XML ID graph | 70,296,950 | 66,164,459 |

The graph was held out of training. Callgrind counted query compilation
and evaluation separately. The plans and outputs matched. Both GCC
builds treated compiler warnings about shadowing, conversions and
potentially uninitialized variables as warnings.

### Link-time optimization

The same GCC experiment also tested link-time optimization alone and
with profile-guided optimization. The cold CLI rows count the full
`xquery --explain` invocation, including startup and writing the plan.
The evaluation rows count just the evaluator.

| Operation | GCC Release | Link-time optimization | Link-time and profile-guided |
| --- | ---: | ---: | ---: |
| Cold workbook CLI | 26,768,655 | 25,277,870 | 22,682,026 |
| Cold C experiment CLI | 297,562,857 | 280,992,305 | 248,682,917 |
| Evaluate the workbook query | 2,101,741,956 | 1,940,490,143 | 1,643,428,126 |
| Evaluate the C experiment query | 596,353,920 | 557,227,509 | 482,325,031 |
| Evaluate the XML ID graph | 70,296,950 | 63,322,481 | 64,415,998 |

The plans and outputs matched for all three builds.

## Reading collection wildcards through stored spans

The `?*` lookup on one array now uses the same member projection as
`array:items`, so it can retain the stored pieces of a joined array.
The register cardinality plan can count wildcard results from a stored
map or array without constructing those results. Map iteration reads
entries in order through the existing cursor.

A query that reads indexed positions from a joined array and counts
the two large ranges in a map went from 596,816,504 to 29,857 native
instructions. Both runs returned the same values.

## Preserving packed storage through slices

A slice of a stored vector keeps its base sequence alive. Downstream
operators can use the base's type information and the slice's offset
to read the corresponding run directly. A short XML slice that is
copied can still store node numbers and retain the tree once.

| Slice and downstream operations | Before | After |
| --- | ---: | ---: |
| Type checks and array construction over 16,000 XML nodes | 14,727,394 | 2,760,893 |
| Sum, average and bounds over 60,000 stored integers | 277,296,565 | 140,014,222 |

Both results matched, including the identities of nodes read back
from the array. The XML benchmark uses positional predicates to take
the slice. A separate `subsequence` pipeline that streams its producer
used about the same instructions before and after this change.

## Running captured scalar functions in registers

An ordinary call can start an existing scalar program with the
closure's captured integers and Booleans in the registers assigned
to them at compile time. Wider values and arithmetic overflow use
ordinary evaluation with the original captured values.

Calling a captured two-coefficient function 50,000 times went from
197,255,573 to 133,255,573 native instructions. The checksum and the last
value matched. A regression test checks the arbitrary-precision fallback.

## Packing materialized node selections

When a builder finishes a large selection from one arena, its vector
can keep four-byte node numbers and one reference to the tree. It
preserves the supplied order and duplicates and records whether the
numbers are already in document order. Later operators can use the
same packed storage they receive from a physical path.

The XML `subsequence` pipeline that materialized 16,000 nodes went from
19,016,279 to 13,441,353 native instructions. Type checks, the array
size and original node identities matched. The workbook and C queries
produced identical bytes with increases of about 0.004% and 0.14% at
this checkpoint.

## Slicing stored concatenations

When all part lengths are known, a slice can locate its boundaries
with the concatenation's cumulative lengths. It retains the whole
parts between those boundaries and trims the boundary parts in their
original representation. Positional predicates can use the same
operation. A deferred producer still reads only the requested prefix.

Selecting across three ranges containing 2.4 million items went from
2,883,367,952 native instructions to 26,684 with identical results.
A regression also checks both sides of a boundary between two
billion-item ranges.

## Solving predicates over position and length

A Boolean predicate can use `position()` as the scalar program's input
and `last()` as a captured constant. The existing range solver turns
proved comparisons into positions. For a contiguous selection or two
contiguous pieces, the evaluator can slice the original input directly.

On 300,000 stored values, selecting the tail, excluding one position,
and selecting the midpoint went from 1,658,884,712 instructions to
29,013. The results matched. The tests also check that a division by
zero in the bound still reports its original error.

## Reducing exact decimal columns

On a stored decimal column, `sum` and `avg` can align short
coefficients and accumulate them in a checked machine integer. The
evaluator processes values in their original order and uses decimal
arithmetic when a coefficient, scale, or intermediate total exceeds
the machine representation. The average still uses the decimal
division rules.

Summing and averaging a column of 120,000 decimals went from
1,473,554,291 to 377,737,150 native instructions, a 3.90× reduction
with identical results. The benchmark includes constructing the column
from four decimal literals. A regression checks the result type and
the arbitrary-precision fallback.

## Sorting exact decimal keys by byte

For a decimal with at most 15 coefficient digits and a supported
scale, the adjusted exponent and padded coefficient fit in a signed
64-bit sort key. This preserves exact decimal order, including ties
between values written with different scales. The existing stable
radix sorter can use these keys for both `sort` and `order by`.
Wider values or mixed numeric columns use the ordinary comparator.

| Workload | Before | With exact decimal keys |
| --- | ---: | ---: |
| Sort 80,000 decimals | 808,331,237 | 339,292,506 |
| Stable two-key order of 50,000 rows | 934,025,629 | 564,439,879 |

Both workloads produced identical output. The workbook and C queries
also matched, with fewer than 0.02% additional instructions each
since the previous measured checkpoint.

## Reusing small XDM cell allocations

After releasing a cell's contents, an item heap using the default
allocator can retain one small allocation per slot and reuse it only
for the same byte count and a compatible alignment. The cache retains
at most 8 KiB, drains on memory pressure and at heap finalization,
and stays disabled for custom or explicitly bounded heaps.

| Workload | Before | With cell reuse |
| --- | ---: | ---: |
| Format and measure 60,000 integers | 188,043,244 | 175,685,664 |
| Workbook compiler query | 2,049,486,569 | 2,006,915,022 |
| C experiment query | 584,384,685 | 576,728,726 |

All three outputs matched. Recycling allocations reduced the workbook
and C query counts by 2.08% and 1.31%. The changes use the item heap's
injected allocator for every backing allocation and release.

## Looking up XML descendants by attribute

An equality predicate on a named descendant can use the document's
existing attribute index. The executor limits matches to the origin's
preorder interval and excludes the origin itself. It preserves
document order and still uses ordinary evaluation for schema-typed
attributes and other collations.

For 1,500 probes over a 24,448-person XMark document, evaluation
over a preloaded tree went from 4,712,729,597 to 82,426,162 native
instructions, a 57× reduction. Including `doc()` inside the measured
query went from 5,783,548,550 to 1,153,236,491 instructions. The XML
parser accounts for most of the remaining instructions in that run.
Both outputs matched, and a regression covers repeated values in
different subtrees and a matching attribute on the origin.

## Seeking into attribute matches by subtree

The document attribute index now stores sorted attribute numbers in
a contiguous array for each hash bucket. The executor uses the same
binary search as the element-name index to limit a bucket to a subtree.
The index keeps one posting per indexed attribute and checks the name
and value of candidates to account for hash collisions.

Looking for a common attribute value across 400 late subtrees went
from 96,243,746 native instructions to 9,707,629, with the same 4,000
matches. On the scaled XMark workload of mostly unique IDs, building
the index and running the query went from 82,426,162 to 84,526,388
instructions. The packed index saves the old link slot for every
document node that is not an attribute.

## Constructing short XML text on the stack

XQuery and XSLT constructors can join up to 64 bytes of text in
their local workspace. Longer values grow through the injected
allocator and preserve the prefix already written. Attributes, text
nodes, comments, processing instructions, and namespace constructors
share the buffer.

Constructing 30,000 rows with computed attributes and text went
from 549,090,286 to 517,200,277 native instructions. The workbook used
2,002,042,088 instructions and the C experiment used 574,336,622.
The outputs matched, and the regression checks that a constructor
crossing the buffer boundary preserves both its prefix and suffix.

## Parsing short exact decimals

The decimal parser already identifies and validates the integer and
fraction digit spans. With at most 18 digits, it now accumulates the
coefficient in a machine integer and sets the decimal exponent from
the fraction length. Longer values still use libmpdec's text parser.
Decimal casts share this lexing pass.

Casting and reducing 100,000 decimal strings went from 977,216,215
to 907,972,335 native instructions. The results matched. Tests cover
the digit limit, the boundary between the two paths, signed zero,
and allocation failures.

## Delivering proven element results into their parent

The compiler can prove that a function's result constructs one
element through a chain of local bindings or conditionals. When
the declared result type accepts that element, the return conversion
becomes an identity. The evaluator can run the constructor in tail
position and let it write into the receiving XML builder. A more
specific result type, such as a named element, still needs its check
unless independently proved.

Constructing 20,000 typed function results inside one XML tree went
from 327,164,595 to 238,037,927 native instructions. The workbook
and C queries also matched at 1,988,490,957 and 570,508,113 instructions.
The regression exercises namespace-qualified children and an invalid
named element result inside a catch.

## Casting numbers from stored XML text

A singleton untyped attribute or element with a flat text value can
pass its stored bytes directly to the numeric cast. This extends the
integer shortcut to decimal, float, and double. Complex element text,
schema-typed values, and other operands still use ordinary atomization.

In the 50,000-row fixture, three casts per row followed by numeric
reductions went from 751,772,839 to 638,142,424 native instructions.
The outputs matched. The workbook used 1,984,875,296 instructions and
the C query used 570,529,479, with their outputs unchanged.

## Checking integer overflow once per block

For a full block of additions or subtractions, the executor can
compute with unsigned bits and collect the signed overflow flags
without a branch per item. The compiler can vectorize these loops.
An overflow in any lane discards the private result and reruns the
ordinary arithmetic, which can return an arbitrary-precision integer.

Projecting 180,000 stored integers with a mixture of additions,
subtractions, and modulo went from 41,672,228 to 27,711,940 native
instructions. The results matched. A regression checks both signed
overflow directions after the first block has completed.

## Proving integer register bounds before projection

A straight-line register program over a known integer range can
propagate minimum and maximum values through its arithmetic.
The evaluator then omits checks on operations proved safe for every
input. An unproved operation still runs with its ordinary checks.

Projecting 300,001 values through a mixture of multiplication,
addition, and subtraction went from 25,329,799 to 21,655,531 native
instructions. The checksum and sampled values matched. A range
whose products cross the signed integer limit still returns the
arbitrary-precision results.

## Reusing register plans for repeated loops

A bounded cache keeps scalar loop programs and their capture layouts
within one evaluation. Each iteration still reads and checks its
current captures. The cache also records which loop shapes the
scalar compiler could not lower, then releases all entries when
the evaluation ends.

Running the same 136-item projection 5,000 times with a changing
captured offset went from 79,494,809 to 70,968,623 native
instructions, with the same checksum. Before the change the
scalar compiler accounted for about 11% of the instructions
on this workload. The workbook and C outputs matched, with
instruction counts within 0.02% of the preceding checkpoint.

## Counting and selecting across document order

The existing preorder indexes can answer `following` and `preceding`
as well as descendant queries. A following count reads the interval
after the origin's subtree. A preceding count reads the prefix and
subtracts the matching ancestors. For an attribute, both operations
use its owner's position. A named `[last()]` can start at the relevant
end of the axis, including the reverse order of `preceding`.

| Preloaded XMark query | Before | After |
| --- | ---: | ---: |
| Count four axis selections per row over 300 origins | 45,109,736,060 | 19,576,226 |
| Read the last preceding and following match over 24 origins | 1,082,960,959 | 2,856,837 |

Both queries produced identical output over the 24,448-person tree.
The tests also check nested elements, comments, attribute origins,
and the `-or-self` axes.

## Storing double columns without item headers

A large homogeneous `xs:double` sequence can store eight bytes per
value. Slices share the packed storage, and numeric reducers can read
it directly. Indexed access and iteration still return `xs:double`
items, including signed zero.

The 100,000-value construction, slice, and reduction benchmark went
from 410,557,817 to 410,945,391 native instructions, an increase of
0.09%. It produced identical output while halving the vector's
per-value storage. The layout provides contiguous operands for
floating-point register programs.

## Executing double arithmetic in register blocks

The scalar compiler can lower a projection whose operands are all
`xs:double` to the same register instruction format used by integer
blocks. The evaluator reads packed operands, applies addition,
subtraction, multiplication, and division in blocks, and writes
directly into a packed result column. Other operand types and
unsupported expressions use the original evaluation path.

A weighted projection over 100,000 doubles followed by reductions went
from 905,849,742 to 357,472,691 native instructions. The results matched,
including the sample value. Tests also check mixed operand fallback,
signed zero, NaN, and infinity. The workbook and C query outputs matched
with instruction counts within 0.04% of the preceding measured checkpoint.

## Preserving numeric promotion within a double block

A double projection can use integer, decimal, and float operands.
The planner keeps their original types and proves each operation
has a double operand before using the ordinary double-promotion
rule. If two non-double operands would compute a value first,
the original evaluator handles that expression at its own precision.

The weighted 100,000-value projection written with ordinary decimal
and integer literals went from 958,050,500 to 357,495,384 native
instructions. Its output matched. The regression checks arithmetic
on both sides of the exact integer limit for doubles.

## Summing an integer polynomial without iterating the range

When a sum consumes a polynomial projection of a stored integer
progression, the register evaluator can compute the total from at most
four successive terms. It follows the scalar instructions to bound
the degree, proves that every intermediate operation fits across the
whole input, and sums the resulting forward differences with binomial
coefficients. Separate bounds for positive and negative terms also
prove that every prefix sum fits. Descending progressions and
position-dependent formulas use the same proof. Cases outside these
bounds use the ordinary path.

Summing a shifted quadratic across 1,200,001 integers went from
68,638,333 to 10,820 native instructions. Both builds returned the exact
integer `144000360025400021`. The fixture is
`tests/bench/instructions/basex/polynomial-range-sum.xq`.

## Parsing short XML integers in one pass

Integer casts in register loops often read short, unpadded values from
XML attributes. The lexical reader validates and accumulates up to
18 digits in one pass. The full parser still handles whitespace,
19-digit signed integers, invalid input, and values outside the
machine integer range.

A weighted reduction over two attributes on each of 100,000 rows went
from 63,571,548 to 52,288,139 native instructions with the same result.
The input generator and query are under
`tests/bench/instructions/basex/numeric-attribute-reduction*.xq`.

## Reusing parsed integer attributes across scans

On a completed XML tree, an integer cast in a register block can
reuse a value read by an earlier block. The first large scan records
demand. A repeat scan can allocate a dense column indexed by node
number. The cache holds up to two attribute names on trees of at most
524,288 nodes. It fills only the rows a scan actually reads, and
records only successful inline casts. Skipped branches and invalid
values retain their original behavior.

Thirty-two weighted reductions across the same 24,000 rows went
from 321,830,117 to 129,883,180 native instructions. The single-scan
control went from 52,288,139 to 52,005,915. Both outputs matched.
The workload is `repeated-numeric-attribute-reduction.xq` in the
instruction benchmark suite. Generate its XML input with
`numeric-attribute-reductions-input.xq` and `--param=rows=24000`.

## Counting siblings by rank

When `count()` consumes a sibling axis, the evaluator can count matches
without constructing a node sequence. Repeated scans of a wide sibling
list can build an ordered array of matches for the parent and node test.
A binary search splits that array at the context node. The evaluator
can pass the count into the next expression, so the optimization also
applies to counts used in tuples and comparisons.

Three sibling counts at each of 300 positions in the 24,448-person
XMark input went from 9,333,075,392 to 18,038,805 native instructions
with the same output. The fixture is `sibling-axis-ranks.xq`.
The counts cover an expanded name, an element wildcard, and `node()`.
The regression also covers mixed XML content, nested elements, and
the sibling-or-self variants.

## Selecting the last sibling in axis order

A sibling step with the predicate `[last()]` can start at the far
end of its parent's children and find the nearest match there. On
the reverse preceding-sibling axis, this returns the earliest
matching sibling in document order. The forward axis starts at
the last child. Both stop at the origin and respect the node test.

Two endpoint lookups at each of 50 positions in the 24,448-person
XMark input went from 617,601,472 to 2,923,180 native instructions
with the same IDs. The fixture is `sibling-axis-last.xq`.

## Reusing slices for XML node-set operations

The first version used index bounds when two operands were slices of
the same ordered node vector and the result formed one contiguous
slice. This covered intersection, overlapping and adjacent union,
and difference that removed a prefix or suffix. The result kept its
document order and original node identities.

Computing intersection, union, and both differences for 300 pairs of
18,000-node slices went from 589,812,594 to 13,968,163 native
instructions. The results matched. Tests also check node identity,
adjacent and disjoint operands, and a difference with two separate
runs. The fixture is `shared-node-slice-sets.xq`.

## Composing node sets from multiple slices

The evaluator can merge several disjoint index intervals from a common
ordered node vector. It tracks membership on each side as it scans the
interval boundaries, then passes the surviving slices on as a sequence.
The same proof lets document-order normalization keep an already
ordered concatenation. A later set operation can reuse the intervals
when all its operands still share the same vector.

Removing the middle of a selection and combining the two remaining
runs with other windows went from 265,744,451 to 9,001,278 native
instructions across 150 repetitions. Output matched. The earlier
single-slice control went from 13,968,163 to 14,421,421 instructions,
an increase of 3.2%. The new fixture is `segmented-node-slice-sets.xq`.

## Passing XML numbers directly into typed function arguments

A function parameter declared as `xs:integer*` or `xs:double*` can
receive packed numeric storage directly from a flat, untyped XML
selection. The conversion reads its XML text with the shared lexical
readers. For doubles, Clinger's fast path uses exactly representable
operands to round short decimal forms. Values outside the fast
conversion use the original coercion rules and diagnostics.

Passing 50,000 prices and 50,000 unit counts into a typed XQuery
function went from 401,610,749 to 50,851,731 native instructions
with identical output. Regressions check signed zero, infinity,
NaN, wider integers, and invalid lexical text. The query and input
generator are `numeric-argument-coercion*.xq` in the instruction suite.

## Building packed columns from explicit XML casts

An explicit mapping such as `@price ! xs:double(.)` can use the same
conversion as a typed function argument. The shared evaluator recognizes
a cast of the context item and fills one packed column from the input
node span. The original mapping handles other casts and supplies the
diagnostic if a lexical value fails conversion.

Casting 50,000 prices and 50,000 unit counts before computing their
statistics went from 192,911,868 to 52,110,367 native instructions.
The XQuery result and the standalone XPath price sum matched their
previous outputs. The fixture is `numeric-attribute-casts.xq`.
In the typed-argument profile, advancing the named axes and assembling
their result spans accounted for 25,150,896 of its 50,851,731
instructions.

## Looking up the last named attribute in a forward path

A forward path that ends in an expanded attribute name can read
the one matching attribute from each element directly. The next
element first checks the preceding match's offset, then looks for
the name if the attribute order differs. The result is still a
span of the original attribute nodes. Wildcard tests use the
general axis walk.

The explicit numeric casts workload went from 52,110,367 to
41,560,393 native instructions. The typed-argument workload went
from 50,851,731 to 40,301,807. Both results matched. The
regression checks a missing attribute, a namespaced attribute,
and attributes at different offsets.

## Counting children and attributes without building sequences

The sibling index also stores the total number of matches for its
parent and node test. Repeated child counts can return that total.
An attribute wildcard reads the element's stored attribute count,
and a named attribute contributes zero or one. The compiler can
select these operations when the last path step has one XML origin
at runtime.

| Preloaded XML workload | Before | After |
| --- | ---: | ---: |
| Two child counts at 300 positions in the XMark person list | 2,813,474,055 | 14,129,123 |
| Wildcard, named, and missing attribute counts on 50,000 rows | 223,406,831 | 116,406,633 |

Both workloads produced identical output. The fixtures are
`child-axis-counts.xq` and `attribute-axis-counts.xq`. The second uses the
XML input from `numeric-argument-coercion-input.xq`.

## Counting across distinct XML origins

A stored node span in document order certifies that its origins are
distinct. Each child or attribute has one parent, so the count of a
child or attribute path can add the matches from each origin, including
when their subtrees overlap. The evaluator reads arena links directly
and reuses the attribute offset across elements. Inputs without that
ordering proof use the general path.

The query in `multiple-origin-axis-counts.xq` counts wildcard and named
attributes, named children, and all child nodes across the same 24,448
XMark people. Evaluation went from 30,281,427 to 7,408,060 native
instructions on the preloaded XML input. The five counts matched.

## Reusing path results across prepared evaluations

A completed XML tree can retain one immutable forward path result of
2,049 to 65,536 node numbers. A new XDM view shares those numbers
and holds a reference to their tree. Reuse requires an exact match
on the starting node, axis steps, expanded names, and step costs.
Counts over the full span also reuse up to eight scalar results keyed
by their axis and node test. A slice or another document takes its own
route through the evaluator.

| Three evaluations of the 24,448-person query | Native instructions |
| --- | ---: |
| SXML before, with one warm-up | 21,485,085 |
| SXML after, including the first evaluation | 7,228,231 |
| SXML after, with one warm-up | 97,966 |
| BaseX 13.1 with the same prepared processor and retained path caches | 510,480 |

Both engines evaluated the same query against already parsed XML
and returned the same five counts. The SXML runner creates a new
dynamic context for each evaluation and reuses the query and document.

## Passing scalar demand through a path helper

The shared IR recognizes a closed helper whose single argument feeds
a forward XML path. The call site still evaluates and checks the
argument. The caller can send a count or existence request through
the helper when its return type accepts every result the path can
produce. Counting accumulates matches directly. An existence test can
finish after the first match. A stricter return type keeps its runtime
check, including cardinality errors.

On the same preloaded document, `path-helper-reductions.xq` counted
people, checked for a person, and checked that a missing element was
absent. Evaluation used 2,745,505 native instructions, down from
5,886,384 at the previous checkpoint, and returned the same results.

## Running consecutive bindings in the register frame

The workbook and C examples spend much of their evaluation inside
the general expression dispatcher. The shared IR now marks bindings
that can execute against their current frame registers. A run can
combine value operations, non-suspending native calls, and axis steps
over singleton nodes. The evaluator writes each result directly to
its destination slot. The next expression resumes normal dispatch
whenever it needs a separate task or another physical plan.

| Complete XQuery evaluation | Before register runs | After |
| --- | ---: | ---: |
| Workbook compiler | 1,985,602,291 | 1,978,168,521 |
| C bootstrap compiler, `memory.c` | 570,572,657 | 567,076,878 |

Both outputs matched byte for byte. The gains were 0.4% and 0.6%.
An ordinary binding could already evaluate many simple operands in
place. The new runs extend that behavior across several bindings and
give the compiler a place to use stronger proofs about their operands.

## What Lua and SQLite teach us about register execution

Lua enters a callee's register frame directly and specializes common
operations on tagged values. SXML now transfers a static call's
arguments directly into the callee frame. The evaluator still charges
the call's logical step and preserves argument ownership, tail position,
and error handling. Consecutive frame operations can also follow
conditional branches. A Boolean register gives the branch its answer
directly. Other values use the full XPath effective Boolean value rules.
[Lua 5.4 VM source](https://www.lua.org/source/5.4/lvm.c.html)

SQLite's bytecode gives each prepared program numbered registers and
lets opcodes act on the register's current value kind. SXML predecodes
positive type guards for unconstrained maps and arrays and for simple
XML node tests. A stored path span can satisfy a matching node type and
cardinality from its existing metadata. A guard miss runs the usual XDM
coercion, including any needed conversion or type error.
[SQLite bytecode engine](https://sqlite.org/opcode.html)

The scalar compiler also propagates type facts along forward edges and
keeps only facts true on every incoming edge. That removes checks already
guaranteed by earlier operations. Single-row execution can consume a
comparison and its following branch together. It performs checked
machine arithmetic directly on the unboxed register values. Overflow and
other values outside that representation use ordinary XDM evaluation.

| XQuery evaluation | Before | After | Fewer instructions |
| --- | ---: | ---: | ---: |
| Branch-heavy integer loop, 200,000 rounds | 90,258,650 | 75,564,526 | 16.3% |
| Workbook compiler | 1,978,453,254 | 1,929,820,350 | 2.5% |
| C bootstrap compiler, `memory.c` | 567,214,689 | 556,323,148 | 1.9% |

These are native Callgrind instruction counts from equivalent Release
builds, against commit `5853d374f`. All three outputs matched byte
for byte. The integer benchmark is `register-branch-loop.xq` and
returns `551878`. The XMark extraction, grouping, and join controls
also returned identical results. Their instruction counts changed
by less than 0.01% across three warmed evaluations.

## Composing register plans

A register plan can open a second XML cursor from a row in the first
cursor. In the nested reduction, `Next c0 -> r0` finds a parent,
`OpenPath c1 <- r0/item` opens its children, and `Next c1 -> r1`
supplies each matching child to `Tally r1`. Exhaustion clears the
destination row on that branch. The verifier checks cursor and row
initialization across all incoming edges.

`CallScalar` can link a named caller to an already compiled scalar
helper. The helper has no captures, tree operations, or calls of its
own. The two frames pass unboxed integer or Boolean values and share
one copy of the helper's instructions. A failed operation returns to
ordinary IR with the original inputs, so overflow and dynamic errors
follow normal XDM rules.

`--explain` prints scalar register operands, constants, target
addresses, and comparisons with a fused single-row branch. A whole
operation dispatched by the evaluator is labeled a register kernel.

| XQuery evaluation | Before | After |
| --- | ---: | ---: |
| Count nested children across 15,000 groups | 38,020,190 | 10,872,109 |
| Three scalar helper calls over 20,000 rounds | 172,677,835 | 30,563,299 |
| Branch-only scalar control | 75,564,577 | 75,564,580 |
| XMark extraction control | 523,953 | 526,223 |

The numbers count native Callgrind instructions during evaluation.
The outputs matched byte for byte. The nested query uses
`nested-register-scan.xq` over a `root` with 15,000 `group`
elements, where group number `i` has `i mod 7` child `item`
elements. The helper query is `linked-scalar-helpers.xq`.

## Propagating path facts across a compilation unit

The compiler summarizes a named XML path helper once when it seals
the unit. A summary describes the forward path from a singleton arena
node. Child and attribute steps determine the result order and the
kind and name of the resulting nodes. A forwarding helper can inherit
the summary if its argument and result checks accept the values the
plan can supply. The pass resolves those dependencies independently of
declaration order, including statically imported functions in the unit.

At each call site the consumer selects the work it needs. A count can
use the arena's axis counter. An existence test can stop at the first
match. A single-axis last-position filter can seek the last matching
node. Callers that need every node receive the actual nodes in order.
Dynamic targets, recursive wrappers, and checks that the summary
cannot prove use ordinary IR evaluation.

| Evaluation over 50,000 child elements | Before | After |
| --- | ---: | ---: |
| Count, exists, and empty through an imported helper | 9,049,406 | 1,868,054 |
| Same query plus a last-node identity check | 13,567,386 | 1,873,047 |

Both queries produced identical output. These are native Callgrind
instruction counts during evaluation against already parsed XML. The
fixtures are `whole-unit-path-demand.xq`, `whole-unit-paths.xq`,
and `whole-unit-items.xqm`. Run the queries from their directory
with a context document containing `/root/group` and 50,000 child
`item` elements.

## Carrying XML row facts into integer reductions

A scalar plan can pass the current row through statically resolved
XQuery helpers. When the input span proves every row is an element,
the compiler can satisfy an `element()` argument check from that
fact. A helper can read a named attribute, cast it to an integer, and
pass the value to another helper for arithmetic.

For `sum($rows ! local:score(.))`, the path still supplies a packed
span of row numbers. The scalar evaluator reads those rows in batches
and feeds the checked integer results directly into the accumulator.
The projection needs no intermediate sequence. Missing attributes,
failed casts, and values or totals outside the machine integer range
fall back to ordinary evaluation, which preserves error codes and
arbitrary-precision results.

| Evaluation over 50,000 rows | Before | After |
| --- | ---: | ---: |
| Sum through a row helper, a field reader, and an arithmetic helper | 282,553,618 | 15,781,230 |

The query returned `3750425000` in both runs. Callgrind counted
native instructions inside `sxml_evaluate_unit` with the XML already
parsed. Run `sum-xml-row-helpers.xq` with the context document
generated by this XQuery.

```xquery
<root>{
  for $n in 1 to 50000
  return <row n="{$n}"/>
}</root>
```

## Planning query-time XML join indexes

The register evaluator can pause a named path after yielding a row.
A count join now uses that producer twice within the same execution.
It first pulls a small prefix to estimate the probe side. While it
builds the query-time index, the producer retains its cursor position.
The join emits the sampled rows in order and resumes from that
position for the rest.

The planner knows the size of the build input and samples up to five
probe rows. When the probe finishes within the cost threshold and
fits the inline table, the evaluator indexes only the requested keys.
Otherwise it builds a hash index of the build keys. Both indexes live
within one evaluation. Each build row contributes at most once to
each matching key, even when it carries the same key more than once.
The plan feeds a report or accumulates a total directly. Incompatible
node types use ordinary evaluation.

| Query and input | Before | After |
| --- | ---: | ---: |
| Report, three probes and eight build rows | 38,298 | 37,274 |
| Report, three probes and 25,000 distinct build keys | 33,083,817 | 20,225,184 |
| Report, three probes and 25,000 build rows sharing two keys | 26,302,612 | 21,853,573 |
| Report, 1,000 probes and 25,000 distinct build keys | 34,050,475 | 30,881,447 |
| Report, zero probes and 25,000 build rows | 33,078,656 | 2,719,320 |
| Total, three probes and 25,000 distinct build keys | 430,715,764 | 20,220,919 |
| Total, 1,000 probes and 25,000 distinct build keys | 449,988,192 | 30,405,911 |

Callgrind counted native instructions in `sxml_evaluate_unit`,
including plan selection and index construction, against already
parsed XML. All results matched. Generate the context document
with `make-query-time-join.xq` by supplying `probes`, `rows`, and
`keys`. Run `join-field-helpers.xq` for the report or `join-counts.xq`
for the total.

## Resuming register producers in queries and stylesheets

A named forward path can supply a cursor to a native sequence function.
The demand pass defers an eligible single-reader binding. At runtime a
completed XML arena supplies the path cursor, which advances only when
the consumer asks for another item. The cursor retains its current axis
and position between reads. It counts examined nodes against the step
budget and preserves document order and node identity. Consumers such as
`take-while` can stop early, and another resumable sequence function can
sit between the scan and its final consumer.

XSLT uses the same demand pass and evaluator. Its lowering can bind the
result of a select expression before the surrounding template uses it.
The count-join plan recognizes that binding, stores the integer total in
its slot, and resumes the remaining template instructions. The two
query-time index strategies use the same runtime selection as in XPath
and XQuery. Shapes and sources outside these proofs use ordinary
evaluation.

| Workload over 25,000 auction rows | Before | After |
| --- | ---: | ---: |
| Prefix selected by an XPath expression | 2,349,205 | 101,176 |
| Prefix selected by an XQuery expression | 2,351,852 | 103,929 |
| Prefix selected inside a matched XSLT template | 2,305,694 | 58,054 |
| XSLT join total with three probe keys | 502,042,699 | 20,177,829 |
| XSLT join total with 1,000 probe keys | 520,804,585 | 30,425,430 |

Callgrind counted native instructions in `sxml_evaluate_unit`,
including plan selection and index builds, with the XML already
parsed. Every result matched. The XPath join already used the
optimized plan and stayed near 20.2 million instructions. The prefix
query is `register-path-prefix.xq`. The two stylesheet fixtures are
`register-path-prefix.xsl` and `register-join-counts.xsl`. Generate the
input with `make-query-time-join.xq` using 25,000 rows and distinct keys.

## Avoiding repeated work on OpenStreetMap

The Monaco profiles showed three different costs. Inventory spent nearly
all its evaluator instructions recounting children. Highway grouping
paid for individual XPath steps and group tuples. Way-node resolution
spent most of its instructions comparing the same node ID against many
reference strings.

The evaluator now batches named child counts into one sibling walk for
cache misses. It retains the counts on the immutable tree and formats the
report directly when the consumer needs text. The register planner also
lets an attribute filter feed a grouping counter as it walks the path.
Only group keys and counts survive the scan, and the final sort orders
those keys.

An equality filter with a stored list of string probes can build a small
hash table of the probe values and scan named child attributes once.
Matches leave the scan as packed node numbers in document order.
Unsupported attribute annotations, collations, and probe types still
use ordinary evaluation.

| Monaco evaluation | Previous SXML | Updated SXML | BaseX 13.1 |
| --- | ---: | ---: | ---: |
| Inventory | 10,503,634 | 11,397 | 22,047 |
| Highway classes | 95,293,926 | 16,696,903 | 71,484,040 |
| Resolve way nodes | 3,556,472,564 | 118,857,561 | 142,590,975 |

Callgrind counted native instructions for one prepared evaluation after
one warm-up per engine. All results matched byte for byte. The benchmark
separates loading and query preparation from evaluation. These rows
measure the Monaco extract, which has 10,302,980 bytes of XML.

### Stop at the requested prefix

The way-node query asks for the first 32 primary ways. Before resolving
their node references, the old plan filtered every way and applied
`position() le 32` to the result. The new register plan looks for one
`tag` child that satisfies both attribute predicates on each way. It
stops looking for tags after the first witness and stops looking for
ways after the 32nd match. It can take this path on raw XML because the
parser guarantees untyped attributes and the comparisons use codepoint
collation.

On Monaco this reduced way-node resolution from 118,842,283 to
21,007,547 instructions in batch profiles. The remaining cost is
dominated by scanning the `node` elements and testing their IDs
against the collected references.

### Read the join key during the scan

The next profile showed the membership scan reconstructing a node
reference for each candidate and looking up its ID twice, first to
find the attribute and then to read it. The arena cursor now returns
the stored key and candidate node number together. Only matching node
numbers go into the result. In a fresh-process Monaco comparison
with equal warm-up, this cut the resolution query from 21,008,724
to 17,925,023 instructions. The result matched byte for byte.

| Monaco batch evaluation | SXML | BaseX 13.1 |
| --- | ---: | ---: |
| Inventory | 11,406 | 23,726 |
| Highway classes | 16,561,030 | 79,460,413 |
| Resolve way nodes | 17,923,442 | 147,038,580 |

These are native instruction counts from one evaluation after one
warm-up per workload. All three results matched byte for byte.

### Loading and query preparation

The OSM benchmark runner in `tests/bench/instructions/osm` can load an
extract once per engine and put each query's evaluation in its own
Callgrind region. The batch cost run measures the load and each query
preparation separately in the same process. Each engine reads the
XML bytes before the load region begins.

| Monaco phase | SXML | BaseX 13.1 |
| --- | ---: | ---: |
| Load XML | 8,671,932,499 | 3,837,126,223 |
| Prepare inventory | 786,911 | 1,083,090,041 |
| Prepare highway classes | 823,243 | 36,347,022 |
| Prepare way-node resolution | 1,727,149 | 35,917,455 |

The loading region covers parsing and building the in-memory document.
Preparation includes JVM work triggered during BaseX compilation,
with most of that initialization paid by the first preparation.
BaseX binds the document before optimizing the query. SXML binds it
when the prepared query is evaluated.

### Evaluate without a warm-up

With a loaded document and zero warm-up evaluations, the first
inventory read still scans the root element's children to populate
its counts. BaseX folded the inventory string during preparation.
The Monaco results used the same compile and cache policies as the
warmed runs and changed only the number of warm-up evaluations.

| Monaco first evaluation | SXML | BaseX 13.1 |
| --- | ---: | ---: |
| Inventory | 2,680,505 | 239,808 |
| Highway classes | 16,561,627 | 156,800,274 |
| Resolve way nodes | 17,877,725 | 223,167,168 |

All three outputs matched. Loading and preparation were outside
each measured region.

### Check the larger extract

The Luxembourg extract is 790,647,911 bytes, about 77 times the size
of the Monaco input. The batch profiles used the same query order,
the same XML bytes, and one warm-up per query in each engine.
All three results matched byte for byte.

| Luxembourg batch evaluation | SXML | BaseX 13.1 |
| --- | ---: | ---: |
| Inventory | 11,215 | 23,726 |
| Highway classes | 1,332,591,913 | 4,289,192,771 |
| Resolve way nodes | 1,166,484,103 | 11,354,847,647 |

The bounded scan and join-key changes reduced the SXML way-node
query from 8,948,906,772 instructions to 1,166,484,103 on Luxembourg.
The query resolved all 210 distinct node IDs in the first 32
primary ways and matched BaseX's exact coordinate sums.

The separate Luxembourg cost profiles measured the initial load and
each query preparation in their own Callgrind regions. File reads
preceded the load region, and each engine prepared the queries in
the same order over its retained document.

| Luxembourg phase | SXML | BaseX 13.1 |
| --- | ---: | ---: |
| Load XML | 649,265,937,497 | 250,050,857,628 |
| Prepare inventory | 787,168 | 1,082,731,237 |
| Prepare highway classes | 824,535 | 36,315,104 |
| Prepare way-node resolution | 1,732,712 | 35,958,895 |

SXML used 2.60 times as many instructions to load Luxembourg.
Loading dominates a fresh run on either engine. The gains in the
evaluation table apply once the document is in memory. As in
Monaco, the BaseX preparation counts include JVM work triggered
during compilation and optimization.
