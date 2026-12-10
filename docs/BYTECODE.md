# Precompiled program containers and linear register bytecode

This document describes the architecture for compiling XPath 4.0, XQuery 4.0,
XSLT 4.0, and Schematron programs into portable binary containers (`.sxmlc`,
or embedded C byte arrays) and executing them on a linear register bytecode VM.

The design has two layers that share one relocation and wrapper contract:

1. **A QuickJS-style binary container** (`sxml compile` / public save-and-load
   API) that packs a compiled program, its symbol/type/constant tables, and its
   language sidecar so a fresh process loads and runs it without parsing or
   lowering source text.
2. **A linear register bytecode backend** lowered from post-pass `sxml_ir_unit`,
   replacing the ANF expression tree walker in `src/evaluator.c` with a dense
   register-machine instruction stream while keeping `sxml_ir_unit` as the
   optimizer IR.

## Why

### 1. Cold compilation dominates short-lived and CLI workloads

Every CLI invocation and fresh `sxml_processor` today parses source text with
tree-sitter, builds an `sxml_ast` (and for XSLT, parses XML, evaluates
`use-when` and shadow attributes, and builds an `sxml_xslt_ast` with one sub-AST
per expression, pattern, and AVT), resolves names and native function
signatures, lowers to `sxml_ir_unit`, runs seven IR passes, seals derived
caches, and compiles physical plans.

Measured baselines in this repository:

- In the C bootstrap experiment (`spikes/c-bootstrap/prepare-query-asts.c`,
  commit `5d4949d03`), ~37% of the 1.38 billion instructions spent compiling
  `src/version.c` went to compiling the compiler's own five XQuery modules.
  Embedding only the parsed `sxml_ast` cut `src/version.c` wall time from
  170.0 ms to 86.6 ms — even though static analysis, lowering, IR passes,
  sealing, and `emit.xsl` compilation still ran from scratch every time.
- In commit `e84ff8610` (`tests/bench/instructions/compile_bench.c`), three
  fresh-processor compiles of `docs/book/workbook/compile.xq` cost 113,925,725
  instructions (~38M per compile), dominated by parsing, AST construction,
  lowering, and passes.
- Every fresh `sxml_processor_initialize` also invokes the full XPath parser
  16 times in `sxml_function_library_declare_record_types`
  (`src/function_library_records.c`) to parse built-in `fn:*` record-type
  strings, and every `sxml_xslt_stylesheet` allocates its own
  `sxml_function_library` over `*sxml_function_library_xslt_parts()`.

### 2. Memory footprint and evaluator complexity of walking `sxml_ir_unit`

`sxml_ir_unit` is an administrative normal form (ANF) IR designed for analysis
and rewriting (`src/ir_internal.h`, `src/ir_pass_internal.h`). Every expression
node is a large tagged union carrying three derived-plan pointers, a 16-byte
`sxml_ir_source_span`, flags, and a union sized to the largest payload
(`sxml_ir_stream`, `sxml_ir_apply_templates`, `sxml_ir_node_construction`).
Straight-line `LET` chains scatter across expression indices and allocate
task-stack frames unless caught by one of five layered fast paths bolted onto
`src/evaluator.c` (9,015 lines): `sxml_run_frame_registers`,
`sxml_forward_path`, `sxml_ir_attribute_lookup`, `sxml_ir_named_dispatch`, and
`sxml_register_plan` (plus `sxml_scalar_plan` in `src/evaluator_scalar.c`,
2,021 lines).

Native Callgrind controls (`tests/bench/instructions/README.md` and
`tests/bench/instructions/basex/README.md`) establish what each layer actually
buys:

- **Unboxing** (`sxml_register_plan`, `sxml_scalar_plan`) delivers the 16x–18x
  speedups on data-heavy queries (XMark join 65.3M -> 3.53M instructions) by
  operating on arena cursors, borrowed UTF-8 slices, and `int64_t` registers.
- **Replacing ANF dispatch with linear register bytecode** delivers ~1.5x–2x on
  general control-heavy code (bounded by the graph BFS control: 333.7M fused
  evaluator vs. 179.3M handwritten C over boxed XDM), shrinks compiled code and
  serialized images by ~5x–15x via dense instruction words and out-of-band
  `pc2line` spans, and replaces the multi-tier tree walker with one uniform
  loop that preserves D71 (no C recursion) and resumable execution.

## How data travels

```text
  COMPILE TIME (source -> container)
  ==================================
  XPath text / XQuery (+ .xqm modules) / XSLT (+ includes, imports, packages) / Schematron
       |
       v   tree-sitter / XML parse + XSLT static preprocessing
  sxml_ast / sxml_xslt_ast
       |
       v   static analysis + lowering (per-language front ends)
  sxml_ir_unit  (flat index-addressed ANF + XSLT sidecars)
       |
       v   sxml_ir_run_passes (verify, descendant, filter-index, fusion, hoist, demand, global-read)
  optimized sxml_ir_unit
       |
       +---> [Stage A: container over post-pass sxml_ir_unit]
       |
       v   [Stage B: linear bytecode codegen]
  sxml_bytecode_unit (compact register instructions + pc2line + exception/delivery tables)
       |
       v   sxml_program_image_encode (portable tables, stable native IDs, tagged XDM constants)
  .sxmlc binary container  (file, buffer, or C byte array)

  LOAD & RUN TIME (container -> result)
  =====================================
  .sxmlc bytes + target sxml_processor
       |
       v   header + compatibility check (version, language, optional features, limits)
       v   relocate name pool + re-sort XSLT rule_buckets
       v   relocate type registry (built-in, structural, fn:* records, nominative records)
       v   resolve native function IDs (per-language + processor optional features)
       v   decode tagged XDM constants + language sidecar
       v   strict verify (hardened sxml_ir_verify / bytecode verifier)
       v   seal derived plans (or execute linear bytecode directly)
  sxml_xpath_expression / sxml_xquery_query / sxml_xslt_stylesheet
       |
       v   ordinary public evaluate / transform API
  XDM result / serialized output
```

Keeping `sxml_ir_unit` as the optimizer IR means all seven IR passes and the
physical plan matchers stay simple over ANF. The container's outer relocation
layer (names, types, native symbols, constants, and language sidecars) is
identical in Stage A and Stage B; only the code section changes when switching
from `sxml_ir_unit` arrays to linear register bytecode.

## Container format and relocation contract

An `sxml_ir_unit` or `sxml_bytecode_unit` cannot be memory-mapped directly across
processors or processes because it contains processor-local IDs and
process-local pointers. Every container starts with a self-describing header
followed by length-prefixed sections in little-endian canonical encoding.

### Header and compatibility checks

| Field | Purpose |
| --- | --- |
| Magic + format version | `"SXMLC\0"` + major/minor version + internal IR/ISA fingerprint. Mismatches fail immediately with `SXML_STATUS_UNSUPPORTED_FEATURE` or `SXML_STATUS_MALFORMED_INPUT`. |
| Language tag | `XPATH`, `XQUERY`, or `XSLT` (selects `sxml_evaluator_<lang>_parts()` and the language sidecar). |
| Required optional features | Bitmask or list of feature names (`full-text`, `expath-file`, `exi`, `graph`, `lex`, `source-code`, `html`, `invisible-xml`, `xslt-transform`, `uca-collation`, etc.). Loader refuses images requiring features absent on the target `sxml_processor` (preserving D184 security). |
| Processor flags | `reads_query_text_as_xml_1_1`, `reads_source_locations` (passed to `sxml_processor_note_program`), `is_untrusted`. |
| Bounds summary | Total names, types, functions, expressions/instructions, constants — checked against the target processor's `sxml_processor_limits` before allocating. |

### Relocation tables

1. **String and name tables (`sxml_name_pool`).**
   - Built-in namespace URIs (`0 .. SXML_NAMESPACE_WELL_KNOWN_COUNT - 1`) keep
     their fixed identifiers.
   - Custom namespace URIs, namespace prefixes, and expanded names `(uri_index,
     local_name)` are stored in program-local tables.
   - On load, each entry is interned once into `processor->name_pool` to build
     dense `uint32_t` remap tables.
   - `SXML_NAME_TEST_KIND_LOCAL_NAME_WILDCARD` entries store raw pool-owned
     string views (`src/ir.c:1419`) and are re-interned through
     `sxml_ir_unit_add_name_tests`.
   - **Mandatory post-remap invariant:** `sxml_ir_mode.rule_buckets` is binary
     searched by `node_name.index` at runtime (`src/evaluator_template.c:519`)
     and checked strictly sorted by `sxml_ir_verify`. Because interning into a
     non-empty pool does not preserve numeric index order, the loader re-sorts
     each mode's `rule_buckets` after remapping names.

2. **Type table (`sxml_type_registry`).**
   - Built-in types (`1 .. SXML_TYPE_BUILTIN_COUNT - 1`) keep fixed identifiers.
   - Structural item types (`element(...)`, `map(...)`, `record(...)`,
     `function(...)`, `enum(...)`, unions, node/jnode tests) are serialized in
     topological order and rebuilt via `sxml_type_registry_register_item_type`.
   - Built-in `fn:*` record types are resolved by name via
     `sxml_function_library_find_record_type`.
   - User-defined nominative record types (`declare record`, `xsl:record-type`)
     use two-phase registration (`declare_nominative_record_type` followed by
     `define_record_fields`) to support recursive definitions; cross-unit
     same-QName reuse checks structural equivalence or scopes per unit.
   - User-defined XSD schema types and `in_scope_schemas` pointers are not
     interned (`src/types_internal.h:55`). Schema-aware programs are rejected
     cleanly at compile-to-container time in v1 (`SXML_STATUS_UNSUPPORTED_FEATURE`)
     until precompiled schema images or load-time schema binding are added.

3. **Native function symbol registry (`const sxml_native_function *`).**
   - Raw `sxml_native_function *` pointers appear in `STATIC_CALL`,
     `FUNCTION_REFERENCE`, and native function items inside `constants[]`.
   - `(function_namespace, local_name)` alone is **not** unique:
     `sxml_function_library` allows disjoint-arity overloads, eight internal
     rows collide on `(fn, local_name)` with public rows,
     `sxml_cursor_select_function` has an empty name, and compiler-internal /
     file-static rows exist across 17+ files.
   - **Dead-code stripping constraint (D227 / `optional_feature_internal.h`):**
     an XPath-only binary must not link XSLT or unused optional features.
     Therefore, native targets are encoded as `(scope, symbol_key)`:
     - Public library rows resolve against the language's registered library
       parts (`sxml_function_library_<lang>_parts()`) or an enabled optional
       feature's `sxml_native_function_view`, keyed by `(namespace, local_name,
       min_arity, max_arity)` (or stable per-part row index).
     - Compiler-internal rows register in per-language static internal tables
       (`sxml_xpath_internal_native_rows()`, `sxml_xquery_internal_native_rows()`,
       `sxml_xslt_internal_native_rows()`), each linked only by its language
       loader. Optional-feature internal rows live on the feature definition
       itself.

4. **Tagged XDM constant pool (`constants[]`) and `annotation_copies[]`.**
   - Supports empty sequences, single and multi-item sequences of atomic values
     (preserving derived type IDs and QName prefix + expanded name IDs), maps
     (`src/xslt_lower_control.c:2892`), arrays, and native function items
     (`src/xpath_lower.c:3854`, referencing the native symbol table and
     signature type ID).
   - `function->function_annotations` is serialized as an index into
     `annotation_copies[]` and reconstructed as a view into unit-owned memory.
   - `sxml_ir_raise` error code and description strings are stored in unit-owned
     text memory on load instead of pointing into static literals.

5. **Verification and safety.**
   - Every container loaded from bytes is treated as untrusted input.
   - `sxml_ir_verify` must be hardened before accepting external images (fixing
     the `check_merge` slot bounds bug at `src/ir_verify.c:653`, checking
     `stream->node_test`, `stream->accumulators` arities, `apply->focus` /
     `stream->position_counter` / `stream->fold` slots, `module_number`,
     `static_call.namespace_bindings`, function 1 headers, enum ranges, and
     pool bounds).
   - Pass-computed trust flags (`let.is_deferred`, `let.is_content`,
     `let.has_single_reader`, `coercion.is_identity`, `item_demand`) are either
     verified structurally or recomputed on load; never trusted blindly from
     raw bytes.

## Language sidecars and XSLT AST decoupling

| Language | Sidecar beyond the code unit | Current AST dependency at runtime |
| --- | --- | --- |
| XPath | `static_base_uri` | None (`sxml_ast` destroyed in `src/xpath.c:685`) |
| XQuery | `serialization_parameters` (`output:*`), `revalidation_mode` | None (`sxml_ast` destroyed in `src/xquery.c:434`; parameter document released at `:316`; all imported `.xqm` modules already merged into `unit->modules[]`) |
| XSLT | Output definitions, character maps, `xsl:result-document` descriptors, per-package whitespace rules, invocation manifest, `prefers_xml_for_xhtml`, `static_parameters` | **Four active runtime uses of `stylesheet->ast`** (below) |

### The four XSLT AST couplings to eliminate

1. **Per-package whitespace and type-annotation stripping
   (`src/xslt_whitespace.c`).** Currently `sxml_xslt_strip_document` re-walks
   `stylesheet->ast` declarations on every document to collect `space_rule[]`.
   Compile a flat `sxml_xslt_whitespace_rules` object once during stylesheet
   compilation (per-package rule arrays + `strips_type_annotations` flag). This
   removes `ast` from `sxml_xslt_whitespace_stripping` and speeds up ordinary
   transforms as well.
2. **Live XML `parameter_document` inside `sxml_xslt_stylesheet_outputs`
   (`src/xslt_output.c:415-439,3283-3289`).** `compiled_definition` currently
   retains an `sxml_item parameter_document` and `sxml_node_reference
   parameter_element` so runtime `xsl:result-document` AVTs can merge against
   it. Pre-extract the parameter document's effective parameter texts into the
   definition's arena at compile time so `sxml_xslt_stylesheet_outputs` owns no
   XML DOM nodes and serializes directly to flat records.
3. **Streaming eligibility probe (`sxml_xslt_stylesheet_streams_source`,
   `src/xslt.c:1410`).** Currently calls `sxml_xslt_reads_accumulators` and
   `sxml_xslt_assess_mode` over `stylesheet->ast`. Compute the per-mode
   streamability flag and `reads_uncapturable_accumulators` boolean at compile
   time and store them in the stylesheet's invocation manifest.
4. **Non-default invocations (`sxml_transformation_choose_unit`,
   `src/xslt.c:892`).** Currently `stylesheet->unit` only lowers default-mode
   unstreamed `apply-templates`; passing `--initial-template`, `--initial-mode`,
   `CALL_FUNCTION`, `has_initial_match_selection`, or `streamed_source_uri`
   re-lowers the entire `stylesheet->ast` on every transform. Replace this with
   an **invocation manifest** inside `sxml_xslt_stylesheet`:
   - every public/final named template -> `(name, template_function_index,
     context_item_requirements)`
   - every public/final stylesheet function -> `(name, arity, function_index)`
   - every eligible initial mode -> `(mode_name, mode_index, is_streamable,
     streamed_entry_function, streamed_result_entry_function)`
   - a single `sxml_ir_unit` whose `main` (or direct entry dispatch) handles
     apply-templates, call-template, and call-function without re-lowering
     `stylesheet->ast`. Once all four couplings are gone, `sxml_xslt_stylesheet`
     destroys `ast` at the end of compilation just like XPath and XQuery.

## Linear register bytecode architecture (Stage B)

### Why register bytecode (and not stack bytecode)

QuickJS emits stack bytecode because it compiles directly from a JS AST without
an SSA/ANF intermediate form. SXML already lowers every language into ANF with
explicit dense frame slots (`$1 .. $slot_count`), already runs a register-frame
fast path (`sxml_run_frame_registers`, `src/evaluator.c:8140`), and already has
two register VMs (`sxml_register_plan` and `sxml_scalar_plan`).

A linear **register** bytecode maps ANF slots 1-to-1 to VM frame registers:

- No synthetic `PUSH`/`POP`/`DUP`/`SWAP` traffic between expressions.
- Fixed-width 32-bit instruction words (or compact variable-length words with
  1-byte opcode + `u16` register/constant/jump operands) laid out sequentially
  per function: `code[pc++]` replaces chasing `unit->expressions[idx]` across
  120+ byte unions.
- Source spans move out of the hot instruction stream into a compact `pc ->
  sxml_ir_source_span` table consulted only when raising an error or formatting
  a diagnostic.
- Exception handlers (`TRY_CATCH`) become a QuickJS/JVM-style sorted
  `[start_pc, end_pc, handler_pc, error_slot, catch_clauses]` table, eliminating
  per-entry catching-task pushes in the common non-throwing path.
- Resumable loops (`MAP`, `FILTER`, `SORT`, `QUANTIFIED`, `APPLY_TEMPLATES`,
  `STREAM`, `MERGE`) and higher-order native calls yield cleanly back to the
  explicit call-frame stack (zero C recursion, D71) and remain compatible with
  future suspended storage I/O (`docs/QUERY_STORAGE.md`).
- Specialized unboxed engines (`sxml_scalar_plan`, `sxml_register_plan`) attach
  by function index or `pc` range (or become super-opcodes), preserving the
  16x–18x XMark speedups while the general register VM replaces the 9,015-line
  ANF walker and its bolted-on `frame_opcode` / `forward_path` /
  `attribute_lookup` fast paths.

### Core register instruction groups

| Group | Instructions (representative) | Notes |
| --- | --- | --- |
| Moves & literals | `LOAD_CONST dst, k`, `LOAD_EMPTY dst`, `MOVE dst, src`, `LOAD_GLOBAL dst, g`, `LOAD_GLOBAL_LAZY dst, g` | `LOAD_GLOBAL_LAZY` triggers initializer on `ABSENT`, raises `XQDY0054`/`XTDE0640` on `BEING_COMPUTED`. |
| Control flow | `JUMP off`, `JUMP_IF_FALSE reg, off`, `JUMP_IF_TRUE reg, off`, `SWITCH_ELEMENT reg, table_id`, `RETURN reg`, `RAISE err_id` | `SWITCH_ELEMENT` subsumes `sxml_ir_named_dispatch`. |
| Operators & types | `BINARY dst, op, a, b`, `UNARY dst, op, a`, `CAST dst, src, type_id, flags`, `CASTABLE`, `INSTANCE_OF`, `TREAT`, `COERCE dst, src, type_id, role, guard` | Fast-path integer/boolean/string checks inline before slow helper. |
| Navigation & XDM | `STEP dst, origin, axis, node_test, flags`, `DOC_ORDER dst, src`, `LOOKUP dst, src, key`, `MAKE_SEQ`, `MAKE_MAP`, `MAKE_ARRAY` | Direct arena-cursor step for single-node origins. |
| Calls & closures | `CALL_NATIVE dst, sym, argv, argc, mod`, `CALL_NATIVE_FAST`, `CALL_IR dst, fn_id, argv, argc`, `TAIL_CALL_IR`, `CALL_DYNAMIC`, `MAKE_CLOSURE dst, fn_id, cap_list`, `MAKE_FN_REF` | Tail calls reuse the current frame; `CALL_NATIVE_FAST` skips task allocation for pure non-suspending rows. |
| Iteration & delivery | `LOOP_INIT`, `LOOP_NEXT` (map/filter/quantified/sort), `CONSTRUCT_BEGIN`/`CONSTRUCT_END` (7 node kinds + shallow copy), `DELIVER reg` | Delivering mode streams directly into the active `sxml_tree_builder` (D166). |
| XSLT & streaming | `APPLY_TEMPLATES`, `STREAM_OPEN`, `STREAM_STEP`, `MERGE_RUN` | Uses the same relocated mode/rule-bucket tables. |

## CLI and public API sketch

- **CLI (`apps/sxml/`):**
  - `sxml compile [--language=xpath|xquery|xslt] [--output=FILE] [--format=binary|c] INPUT`:
    compiles a query or stylesheet into a `.sxmlc` container (or a `static const
    uint8_t[]` C header for embedding like `qjsc` / replacing
    `spikes/c-bootstrap/prepare-query-asts.c`).
  - `sxml xpath`, `sxml xquery`, and `sxml transform` accept a `.sxmlc`
    container (auto-detected by magic bytes `"SXMLC\0"` or via `--compiled`)
    with identical execution, `--param`, `--context-item`, and serialization
    behavior.
- **Public C API (`include/sxml/program.h` or language headers):**
  - Follows `docs/C_GUIDELINES.md`: `sxml_` prefix, at most three parameters
    per function, caller-provided memory / `sxml_allocator`, `SXML_NODISCARD`,
    views with lengths, no global mutable state.
  - Export/encode from compiled `sxml_xpath_expression`, `sxml_xquery_query`,
    or `sxml_xslt_stylesheet` into an `sxml_output_stream` or byte buffer.
  - Load/decode into `sxml_xpath_expression`, `sxml_xquery_query`, or
    `sxml_xslt_stylesheet` on any compatible `sxml_processor`.

## Sequenced implementation plan

Each step is a self-contained, testable milestone that leaves the full CTest
suite green under ASan/UBSan and `-Werror`.

1. **Task 1 — Hardening and processor-startup floor**
   - Fix `sxml_ir_verify` (`check_merge` OOB slot bug, missing `stream`/`apply`/`module`/function-1/enum/bounds checks) with negative regression tests.
   - Register the 16 built-in `fn:*` record types structurally in `src/function_library_records.c` so `sxml_processor_initialize` no longer runs the XPath parser 16 times on every cold start.
2. **Task 2 — Decouple XSLT from runtime `sxml_xslt_ast`**
   - **2a:** Precompile per-package `sxml_xslt_whitespace_rules` (`src/xslt_whitespace.c`).
   - **2b:** Pre-extract `parameter_document` parameter texts inside `sxml_xslt_stylesheet_outputs` (`src/xslt_output.c`), removing retained XML DOM handles.
   - **2c:** Add the XSLT invocation manifest + multi-entry dispatch (`src/xslt.c`, `src/xslt_lower.c`) so `sxml_xslt_stylesheet_streams_source` and all invocation kinds run without `stylesheet->ast`, then destroy `ast` at compile time.
3. **Task 3 — Per-language & per-feature native symbol registry**
   - Assign stable symbol IDs to all public, optional-feature, and compiler-internal `sxml_native_function` rows across XPath, XQuery, and XSLT without breaking link-time stripping (`function_library_parts_<lang>.c` and `optional_feature_internal.h`).
4. **Task 4 — Binary container codec (`sxml_program_image`) & `sxml compile` CLI**
   - Implement the container header, name/URI/prefix tables (+ `rule_buckets` re-sorting), type table (+ nominative records), native symbol resolution, tagged XDM constant pool, and language sidecars over post-pass `sxml_ir_unit`.
   - Expose public save/load APIs and `sxml compile` (binary `.sxmlc` and C-array output) + container execution in `sxml xpath` / `sxml xquery` / `sxml transform`.
   - Add round-trip conformance tests across XPath, XQuery, XSLT, and Schematron plus corrupt-input fuzz tests.
5. **Task 5 — Linear register bytecode compiler, verifier, and VM**
   - Lower post-pass `sxml_ir_unit` to compact register bytecode (`src/bytecode_compile.c`), verify (`src/bytecode_verify.c`), and execute (`src/bytecode_vm.c`), keeping `sxml_scalar_plan` and `sxml_register_plan` intact.
   - Run the full W3C QT4 (XPath/XQuery), XSLT 4.0, and Schematron test suites against the bytecode VM for 100% behavioral parity.
   - Switch the `.sxmlc` container's code section to linear register bytecode and simplify/retire the ANF tree-walking paths in `src/evaluator.c`.
6. **Task 6 — Benchmarks and bootstrap verification**
   - Measure cold startup (`instruction_compile`), warm execution (`instruction_bench`), and `spikes/c-bootstrap` end-to-end compile times before and after each milestone under Callgrind (`docs/PERFORMANCE.md`).

## Measured results

Measured on 2026-12-10 with Clang 22.1.8 (`-O3 -DNDEBUG`, x86_64 Linux) under Valgrind Callgrind 3.28.0 (`valgrind --tool=callgrind`), comparing `3b8338c3c` (pre-bytecode ANF IR evaluator + format-1 `.sxmlc`) against `ee02c3069` (linear register bytecode VM + format-2 `.sxmlc` with zero `unit->expressions[]` allocated on load).

### Cold compile vs format-2 `.sxmlc` load (isolated `*_create` vs `*_load`)

| Workload | Source size | `.sxmlc` size | Source compile (Ir) | Format-2 `.sxmlc` load (Ir) | Ratio |
|---|---:|---:|---:|---:|---:|
| XPath (`invoice-check.xpath` over `en16931-invoice.xml`) | 424 B | 2.4 KB | 1,284,653 | 164,832 | 7.8× fewer |
| XQuery (`make-function-compile.xq` with `$count=500`) | 30 KB | 51 KB | 81,282,780 | 2,874,652 | 28.3× fewer |
| XSLT (`tests/bench/xpath-parse.xsl`, 250 EN 16931-shaped rules) | 145 KB | 1.1 MB | 476,971,041 | 39,238,197 | 12.2× fewer |

### Format-1 (IR) vs format-2 (linear bytecode) `.sxmlc` load

| Workload | Format-1 size | Format-2 size | Format-1 load (Ir) | Format-2 load (Ir) | Ratio |
|---|---:|---:|---:|---:|---:|
| XQuery 500 functions | 51 KB | 51 KB | 4,381,677 | 2,874,652 | 1.52× fewer |
| XSLT 250 rules (`xpath-parse.xsl`) | 1.3 MB | 1.1 MB | 113,073,758 | 39,238,141 | 2.88× fewer |

### Warm execution (ANF IR `3b8338c3c` vs linear bytecode VM `ee02c3069`)

| Workload | Pre-bytecode ANF IR (Ir) | Linear bytecode VM (Ir) | Delta |
|---|---:|---:|---:|
| FLWOR map/filter/sort over 400 orders (`sxml_xquery_query_evaluate`) | 4,098,289 | 3,455,609 | -15.7% |
| XSLT 200-entry ledger transform (`sxml_xslt_stylesheet_transform`) | 3,226,954 | 3,108,115 | -3.7% |
| XSLT 250-rule transform (`xpath-parse.xsl`, `sxml_xslt_stylesheet_transform`) | 11,322,049 | 10,957,802 | -3.2% |
| Tail-recursive loop, 5,000 iterations (scalar plan, `sxml_xquery_query_evaluate`) | 1,708,389 | 1,708,489 | +0.0% (parity) |

