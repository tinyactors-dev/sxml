# Architecture

## Query execution

SXML lowers XPath, XQuery, and XSLT into a shared intermediate representation (IR). The evaluator executes that IR and implements XDM values, function calls, and error handling. The register VM complements it by executing eligible regions over arena node handles, scalar values, and compact operator state.

The compiler retains the original IR for each selected region. If a runtime input needs general XDM evaluation, the evaluator can discard the register plan’s private state and execute the original region. The `xquery --explain` command displays the compiled plan.

## Register VM development

| Milestone | What we’re measuring |
| --- | --- |
| Reusable register programs | Can extraction variations share field access, branching, and output instructions? |
| Reductions and joins | Can grouping and joining share a keyed accumulator? |
| Region selection | Can the compiler use consumer requirements and producer guarantees across equivalent query formulations? |
| Shared semantics | Can XPath and XSLT use the same executor with safe conversion, error, and resource boundaries? |
| Plan selection and tuning | When do scans, indexes, and early stopping pay off across cold and warm runs? |

### 1 December 2026 · Extraction prototype

The original XMark extraction query compiles to an 11-instruction program. It reads the price, tests the threshold, then reads the item and buyer only for rows that pass. The program delivers one XDM string to the normal evaluator.

| Three evaluations | Ordinary SXML | Register plan |
| --- | ---: | ---: |
| XMark, 288 closed auctions | 22,989,187 | 1,273,567 |
| Four copies, 1,152 closed auctions | 91,632,207 | 4,947,721 |

Callgrind counts native instructions after the document is loaded and the query is compiled. The original report matched BaseX byte for byte. The scaled report matched ordinary SXML. The prototype specializes flat untyped XML and short unsigned decimals. Other input shapes use the original IR.

[Benchmark methodology](https://github.com/tinyactors-dev/sxml/tree/main/tests/bench/instructions/basex)

### 1 December 2026 · Shared projection and keyed counts

The extraction compiler accepts different field paths, thresholds, literal text, and row separators. A verifier checks register initialization across branches and cursor and buffer use before the evaluator can run a program.

Grouping and joining now share the keyed-count operation. Grouping sorts the keys it emits. The join counts each purchase once per buyer key and probes the table in people order. All three reports use the normal XQuery entry point and match BaseX byte for byte.

| Original XMark, three evaluations | Ordinary SXML | Register plan |
| --- | ---: | ---: |
| Extract auctions by price | 22,989,187 | 1,343,665 |
| Count items by location | 40,586,594 | 2,483,341 |
| Count purchases per person | 65,328,552 | 3,494,270 |

Each register run rebuilds its query-local state. The join also passed a fixture with repeated keys, empty keys, absent keys, and non-ASCII text.
