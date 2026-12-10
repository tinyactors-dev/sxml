#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ir_internal.h"
#include "sxml/memory.h"
#include "sxml/status.h"

/*
 * Linear register bytecode for sxml (docs/BYTECODE.md, Task 5).
 * Internal to sxml.
 *
 * Every post-pass IR function and sub-expression region lowers to a flat
 * array of fixed-width 8-byte register instructions. Local registers
 * 1..slot_count map 1-to-1 to the function's existing frame slots on
 * sxml_dynamic_context.slot_stack; destination 0 means tail return (or
 * direct streaming delivery when the task runs in delivering mode, D166).
 *
 * Source spans move out of the instruction stream into a sorted table
 * consulted only when raising an error.
 */

typedef enum sxml_bytecode_opcode {
    SXML_BYTECODE_NOP = 0,

    /* Data movement & zero-descriptor ops (packed 32-bit atom in operand). */
    SXML_BYTECODE_LOAD_ATOM,
    SXML_BYTECODE_UNARY,
    SXML_BYTECODE_DOCUMENT_ORDER,
    SXML_BYTECODE_FUNCTION_DEFINITION,
    SXML_BYTECODE_GLOBAL_READ,

    /* Control flow. */
    SXML_BYTECODE_JUMP,
    SXML_BYTECODE_JUMP_IF_FALSE_SLOT,
    SXML_BYTECODE_JUMP_IF_FALSE_ATOM,
    SXML_BYTECODE_SWITCH_ELEMENT,
    SXML_BYTECODE_RAISE,

    /* Descriptor-backed leaf operations. */
    SXML_BYTECODE_SEQUENCE,
    SXML_BYTECODE_BINARY,
    SXML_BYTECODE_LOOKUP,
    SXML_BYTECODE_STEP,
    SXML_BYTECODE_CAST,
    SXML_BYTECODE_CASTABLE,
    SXML_BYTECODE_INSTANCE_OF,
    SXML_BYTECODE_TREAT,
    SXML_BYTECODE_COERCE,
    SXML_BYTECODE_MAP_CONSTRUCTOR,
    SXML_BYTECODE_ARRAY_CONSTRUCTOR,
    SXML_BYTECODE_FUNCTION_REFERENCE,

    /* Calls. */
    SXML_BYTECODE_STATIC_CALL,
    SXML_BYTECODE_DYNAMIC_CALL,

    /* Iteration. */
    SXML_BYTECODE_MAP,
    SXML_BYTECODE_FILTER,
    SXML_BYTECODE_QUANTIFIED,
    SXML_BYTECODE_SORT,

    /* Evaluator parts (XQuery / XSLT). */
    SXML_BYTECODE_TRY_CATCH,
    SXML_BYTECODE_CONSTRUCT_NODE,
    SXML_BYTECODE_APPLY_TEMPLATES,
    SXML_BYTECODE_STREAM,
    SXML_BYTECODE_MERGE,

    /* Deferred bindings. */
    SXML_BYTECODE_DEFER_BIND,

    /* Physical-plan fast-path super-opcode (compile-time derived plans). */
    SXML_BYTECODE_TRY_PLAN,

    SXML_BYTECODE_OPCODE_COUNT,
} sxml_bytecode_opcode;

enum {
    /* Non-tail instruction inside a content LET (D166): when running in
       delivering mode, deliver result directly to enclosing receiver and
       bind empty sequence into destination slot. */
    SXML_BYTECODE_FLAG_CONTENT = 1U << 0U,
    /* SXML_BYTECODE_UNARY: minus when set, plus when clear. */
    SXML_BYTECODE_FLAG_UNARY_MINUS = 1U << 1U,
    /* SXML_BYTECODE_DEFER_BIND: binding has a single reader. */
    SXML_BYTECODE_FLAG_SINGLE_READER = 1U << 1U,
    /* Packed atom bit layout: top 2 bits = kind, low 30 bits = index. */
    SXML_BYTECODE_ATOM_KIND_SHIFT = 30U,
    SXML_BYTECODE_ATOM_VALUE_MASK = (1U << 30U) - 1U,
    /* Sentinel PC meaning "absent" (0 is reserved for NOP sentinel). */
    SXML_BYTECODE_PC_NONE = 0U,
};

/* Fixed-width 8-byte linear register instruction. */
typedef struct sxml_bytecode_instruction {
    uint8_t opcode;
    uint8_t flags;
    uint16_t destination;
    uint32_t operand;
} sxml_bytecode_instruction;

_Static_assert(sizeof(sxml_bytecode_instruction) == 8U,
               "sxml_bytecode_instruction must be 8 bytes");

static inline bool sxml_bytecode_pack_atom(sxml_ir_atom atom, uint32_t *packed) {
    if ((uint32_t)atom.atom_kind > 3U) {
        return false;
    }
    uint32_t value = 0;
    switch (atom.atom_kind) {
    case SXML_IR_ATOM_KIND_NONE:
        value = 0;
        break;
    case SXML_IR_ATOM_KIND_CONSTANT:
        value = atom.constant.value;
        break;
    case SXML_IR_ATOM_KIND_SLOT:
        value = atom.slot.value;
        break;
    case SXML_IR_ATOM_KIND_GLOBAL_VARIABLE:
        value = atom.global_variable.value;
        break;
    }
    if (value > SXML_BYTECODE_ATOM_VALUE_MASK) {
        return false;
    }
    *packed = (((uint32_t)atom.atom_kind) << SXML_BYTECODE_ATOM_KIND_SHIFT) | value;
    return true;
}

static inline sxml_ir_atom sxml_bytecode_unpack_atom(uint32_t packed) {
    const sxml_ir_atom_kind kind = (sxml_ir_atom_kind)(packed >> SXML_BYTECODE_ATOM_KIND_SHIFT);
    const uint32_t value = packed & SXML_BYTECODE_ATOM_VALUE_MASK;
    sxml_ir_atom atom = {.atom_kind = kind};
    switch (kind) {
    case SXML_IR_ATOM_KIND_NONE:
        break;
    case SXML_IR_ATOM_KIND_CONSTANT:
        atom.constant.value = value;
        break;
    case SXML_IR_ATOM_KIND_SLOT:
        atom.slot.value = value;
        break;
    case SXML_IR_ATOM_KIND_GLOBAL_VARIABLE:
        atom.global_variable.value = value;
        break;
    }
    return atom;
}

/* Out-of-band source span entry (sorted by pc). */
typedef struct sxml_bytecode_span_entry {
    uint32_t pc;
    uint32_t module_number;
    sxml_ir_source_span source_span;
} sxml_bytecode_span_entry;

/* Per-function entry and code bounds (1-based, indexed by function index). */
typedef struct sxml_bytecode_function {
    uint32_t entry_pc;
    uint32_t first_pc;
    uint32_t instruction_count;
} sxml_bytecode_function;

/* Branch on a non-slot atom (constant or global). */
typedef struct sxml_bytecode_branch {
    sxml_ir_atom condition;
    uint32_t else_pc;
} sxml_bytecode_branch;

/* Binary-search element-name dispatch case (sorted by expanded name index). */
typedef struct sxml_bytecode_switch_case {
    sxml_name_identifier name;
    uint32_t target_pc;
} sxml_bytecode_switch_case;

typedef struct sxml_bytecode_switch {
    sxml_ir_atom input;
    uint32_t default_pc;
    uint32_t first_case_index;
    uint32_t case_count;
} sxml_bytecode_switch;

/* Bytecode loop descriptors (sub-expressions compiled to linear PCs). */
typedef struct sxml_bytecode_map {
    sxml_ir_atom input;
    sxml_ir_focus focus;
    uint32_t body_pc;
    uint32_t body_end_pc;
    uint32_t flags;
    uint64_t item_demand;
    bool is_navigational;
    /* Optional fast-path: body is a single axis step on focus.context_value. */
    bool has_direct_step;
    sxml_ir_step direct_step;
    uint64_t direct_step_item_demand;
    /* Optional IR body index for compile-time scalar loop plans (0 in format-2). */
    sxml_ir_expression_index source_body;
} sxml_bytecode_map;

typedef struct sxml_bytecode_filter {
    sxml_ir_atom input;
    sxml_ir_focus focus;
    uint32_t predicate_pc;
    uint32_t index_key_pc;
    uint32_t index_probe_pc;
    sxml_ir_binary_operator index_key_operator;
    uint64_t item_demand;
    sxml_ir_slot deferred_input;
    bool has_nonempty_deferred_input;
    bool evaluates_once_with_size;
    sxml_ir_expression_index source_predicate;
} sxml_bytecode_filter;

typedef struct sxml_bytecode_quantified {
    sxml_ir_quantifier quantifier;
    sxml_ir_atom input;
    sxml_ir_slot variable;
    uint32_t condition_pc;
    sxml_ir_expression_index source_condition;
} sxml_bytecode_quantified;

typedef struct sxml_bytecode_sort_key {
    uint32_t key_pc;
    sxml_ir_sort_direction direction;
    sxml_ir_empty_order empty_order;
    bool is_composite;
    sxml_ir_atom collation;
    sxml_ir_atom order;
    sxml_ir_expression_index source_key;
} sxml_bytecode_sort_key;

typedef struct sxml_bytecode_sort {
    sxml_ir_atom input;
    sxml_ir_focus focus;
    uint32_t first_sort_key_index;
    uint32_t sort_key_count;
} sxml_bytecode_sort;

/* Bytecode call descriptors (carry item_demand for resumable bodies, D259). */
typedef struct sxml_bytecode_static_call {
    sxml_ir_static_call call;
    uint64_t item_demand;
    sxml_ir_slot deferred_input;
} sxml_bytecode_static_call;

typedef struct sxml_bytecode_dynamic_call {
    sxml_ir_dynamic_call call;
    uint64_t item_demand;
} sxml_bytecode_dynamic_call;

/* Bytecode try/catch descriptor. */
typedef struct sxml_bytecode_catch_clause {
    sxml_ir_name_test_list error_tests;
    sxml_ir_slot error_details;
    uint32_t handler_pc;
} sxml_bytecode_catch_clause;

typedef struct sxml_bytecode_try_catch {
    uint32_t body_pc;
    uint32_t first_catch_clause_index;
    uint32_t catch_clause_count;
    uint32_t finally_pc;
} sxml_bytecode_try_catch;

/* Bytecode node construction descriptor (all 7 constructors + SHALLOW_COPY). */
typedef struct sxml_bytecode_node {
    sxml_ir_expression_kind node_kind;
    sxml_ir_node_construction node_construction;
    uint32_t content_pc;
    bool content_is_sequence;
    sxml_ir_atom_list content_atoms;
} sxml_bytecode_node;

/* Bytecode stream & merge descriptors (zero unit->expressions dependency). */
typedef struct sxml_bytecode_stream {
    sxml_ir_stream stream;
    uint32_t predicate_pc;
    uint32_t body_pc;
    /* 1-based index into program->streams when stream.body is a child STREAM. */
    uint32_t child_stream_index;
} sxml_bytecode_stream;

typedef struct sxml_bytecode_merge_stream {
    sxml_ir_atom anchors;
    /* 1-based index into program->streams. */
    uint32_t stream_index;
} sxml_bytecode_merge_stream;

typedef struct sxml_bytecode_merge {
    sxml_ir_atom tuples;
    uint32_t first_merge_stream_index;
    uint32_t merge_stream_count;
    sxml_ir_slot heads;
    uint32_t order_pc;
    sxml_ir_focus focus;
    uint32_t body_pc;
} sxml_bytecode_merge;

/* Bytecode deferred binding descriptor. */
typedef struct sxml_bytecode_defer {
    uint32_t bound_pc;
    uint64_t item_demand;
    bool has_single_reader;
    /* True when bound_pc starts with a resumable native producer that can yield. */
    bool producer_can_yield;
    /* Optional compile-time forward_path on the deferred expression. */
    sxml_ir_expression_index source_expression;
} sxml_bytecode_defer;

/* Physical-plan hook (only populated for compile-time derived plans; not
   serialized in .sxmlc format 2). */
typedef struct sxml_bytecode_plan_hook {
    sxml_ir_expression_index source_expression;
    uint32_t skip_pc;
    uint32_t forward_continuation_pc;
    uint32_t register_continuation_pc;
} sxml_bytecode_plan_hook;

/* Complete compiled bytecode program owned by sxml_ir_unit. */
typedef struct sxml_bytecode_program {
    sxml_allocator allocator;

    /* Instruction stream (index 0 is a reserved NOP sentinel). */
    sxml_bytecode_instruction *instructions;
    uint32_t instruction_count;

    /* Per-function PC bounds (length = unit->function_count, 1-based). */
    sxml_bytecode_function *functions;
    uint32_t function_count;

    /* Sorted out-of-band source spans (consulted only on error). */
    sxml_bytecode_span_entry *spans;
    uint32_t span_count;

    /* Compact descriptor tables (0-based unless noted). */
    sxml_bytecode_branch *branches;
    uint32_t branch_count;

    sxml_bytecode_switch *switches;
    uint32_t switch_count;
    sxml_bytecode_switch_case *switch_cases;
    uint32_t switch_case_count;

    sxml_ir_atom_list *atom_lists;
    uint32_t atom_list_count;

    sxml_ir_binary *binaries;
    uint32_t binary_count;

    sxml_ir_lookup *lookups;
    uint32_t lookup_count;

    sxml_ir_step *steps;
    uint32_t step_count;

    sxml_ir_cast *casts;
    uint32_t cast_count;

    sxml_ir_type_test *type_tests;
    uint32_t type_test_count;

    sxml_ir_coercion *coercions;
    uint32_t coercion_count;

    sxml_ir_map_entry_list *map_constructors;
    uint32_t map_constructor_count;

    sxml_ir_array_constructor *array_constructors;
    uint32_t array_constructor_count;

    sxml_ir_function_reference *function_references;
    uint32_t function_reference_count;

    sxml_ir_raise *raises;
    uint32_t raise_count;

    sxml_bytecode_static_call *static_calls;
    uint32_t static_call_count;

    sxml_bytecode_dynamic_call *dynamic_calls;
    uint32_t dynamic_call_count;

    sxml_bytecode_map *maps;
    uint32_t map_count;

    sxml_bytecode_filter *filters;
    uint32_t filter_count;

    sxml_bytecode_quantified *quantifieds;
    uint32_t quantified_count;

    sxml_bytecode_sort *sorts;
    uint32_t sort_count;
    sxml_bytecode_sort_key *sort_keys;
    uint32_t sort_key_count;

    sxml_bytecode_try_catch *try_catches;
    uint32_t try_catch_count;
    sxml_bytecode_catch_clause *catch_clauses;
    uint32_t catch_clause_count;

    sxml_bytecode_node *nodes;
    uint32_t node_count;

    sxml_ir_apply_templates *apply_templates;
    uint32_t apply_template_count;

    /* 1-based so index 0 means "no child stream". */
    sxml_bytecode_stream *streams;
    uint32_t stream_count;

    sxml_bytecode_merge *merges;
    uint32_t merge_count;
    sxml_bytecode_merge_stream *merge_streams;
    uint32_t merge_stream_count;

    sxml_bytecode_defer *defers;
    uint32_t defer_count;

    sxml_bytecode_plan_hook *plan_hooks;
    uint32_t plan_hook_count;
} sxml_bytecode_program;

/* Compiles a sealed or post-pass sxml_ir_unit into a verified linear register
   bytecode program (src/bytecode_compile.c). Caller owns *program and frees
   it with sxml_bytecode_program_destroy. */
SXML_NODISCARD sxml_status sxml_bytecode_compile(const sxml_ir_unit *unit,
                                                 sxml_bytecode_program **program);

/* Verifies an untrusted or freshly compiled bytecode program against unit's
   metadata tables (src/bytecode_verify.c). */
SXML_NODISCARD sxml_status sxml_bytecode_verify(const sxml_ir_unit *unit,
                                                const sxml_bytecode_program *program);

/* Releases all memory owned by program. */
void sxml_bytecode_program_destroy(sxml_bytecode_program *program);

/* Finds the innermost source span covering pc, or zeros if none. */
sxml_bytecode_span_entry sxml_bytecode_lookup_span(const sxml_bytecode_program *program,
                                                   uint32_t pc);
