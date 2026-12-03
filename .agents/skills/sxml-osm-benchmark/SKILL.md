---
name: sxml-osm-benchmark
description: Reproduce, compare, or extend SXML's OpenStreetMap storage benchmarks against SQLite or BaseX. Use for Monaco or Luxembourg runs, storage and parser changes, or claims about cold starts, retained queries, import memory, or range I/O.
---

# SXML OpenStreetMap benchmarks

1. Read the [design constraints and benchmark contract](../../../tests/bench/instructions/osm/storage/DESIGN.md). Choose the execution path that matches the claim before running a benchmark.
2. Follow the [reproduction runbook](references/reproduce.md). Start with Monaco to verify toolchain, input, and answer parity. Include Luxembourg before drawing conclusions about scale.
3. For the SQLite comparison, run the indexed native and XQuery paths against the same SQLite projection. Add raw-XML streaming, retained queries, XML/EXI pages, or BaseX when the question calls for them. The runbook links to the existing drivers for each path.
4. Save the input hashes, revision, tool versions, commands, results, residency checks, and raw answer files outside the source tree. Read the raw results before using medians. Diagnose answer mismatches before comparing speeds.
5. Report scope and tradeoffs along with results. Split import and index creation, fresh process startup, retained evaluation, and range I/O. Use wall time for the end-to-end comparison and native C instruction counts to explain evaluator changes.

The [historical results and reproduction commands](../../../tests/bench/instructions/osm/storage/README.md) establish the comparison. The [C embedder guide](../../../docs/STORAGE_INTERFACE.md) explains the public boundaries, and the [indexed-pages example](../../../examples/indexed-pages/README.md) shows how the application chooses and publishes a layout.
