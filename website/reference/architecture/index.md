# Architecture

[C bootstrap experiment](./c-bootstrap) follows the work to compile SXML's
C sources with a compiler written in SXML.

## Query execution

SXML lowers XPath, XQuery, and XSLT into a shared intermediate representation (IR). The evaluator executes that IR and implements XDM values, function calls, and error handling. The register VM complements it by executing eligible regions over arena node handles, scalar values, and compact operator state.

The compiler retains the original IR for each selected region. If a runtime input needs general XDM evaluation, the evaluator can discard the register plan’s private state and execute the original region. The `xquery --explain` command displays the compiled plan.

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
