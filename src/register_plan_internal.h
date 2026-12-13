#pragma once

/* A physical program for an eligible scalar report in the existing IR.
   The original expression is retained at entry for runtime fallback. */
#include "ir_internal.h"
#include "tree_internal.h"

typedef enum sxml_register_opcode {
    SXML_REGISTER_OPEN_PATH,
    SXML_REGISTER_OPEN_TEXT,
    SXML_REGISTER_NEXT,
    SXML_REGISTER_READ_FIELD,
    SXML_REGISTER_DECIMAL_GE,
    SXML_REGISTER_JUMP_FALSE,
    SXML_REGISTER_APPEND_ROW,
    SXML_REGISTER_JUMP,
    SXML_REGISTER_FINISH_TEXT,
    SXML_REGISTER_BUILD_JOIN_COUNTS,
    SXML_REGISTER_OPEN_HASH,
    SXML_REGISTER_HASH_COUNT,
    SXML_REGISTER_SORT_KEYS,
    SXML_REGISTER_NEXT_KEY,
    SXML_REGISTER_LOOKUP_COUNT,
    SXML_REGISTER_OPEN_REDUCTION,
    SXML_REGISTER_TALLY,
    SXML_REGISTER_FINISH_REDUCTION,
    SXML_REGISTER_ATTRIBUTE_TALLY,
    SXML_REGISTER_OPEN_VALUES,
    SXML_REGISTER_NEXT_VALUE,
    SXML_REGISTER_CAST_INTEGER,
    SXML_REGISTER_INTEGER_BINARY,
    SXML_REGISTER_ADD_INTEGER,
    SXML_REGISTER_AFFINE_SUM,
    SXML_REGISTER_OPEN_DISTINCT,
    SXML_REGISTER_NEXT_INDEX,
    SXML_REGISTER_NEXT_MEMBER,
    SXML_REGISTER_ADD_DISTINCT,
    SXML_REGISTER_FINISH_DISTINCT,
    SXML_REGISTER_APPEND_MAP_KEYS,
    SXML_REGISTER_COUNT_COLLECTION,
    SXML_REGISTER_READ_STRING_LENGTH,
    SXML_REGISTER_TEST_STRING_CONTAINS,
    SXML_REGISTER_SUM_POLYNOMIAL,
    SXML_REGISTER_TALLY_JOIN,
    SXML_REGISTER_TEXT_EQUALS,
    SXML_REGISTER_REPORT_CHILD_COUNTS,
    SXML_REGISTER_CHILD_WITNESS_PREFIX,
} sxml_register_opcode;

typedef struct sxml_register_instruction {
    sxml_register_opcode opcode;
    /* What the instruction reads or selects: a cursor, a field, a text
       register, an arithmetic operator or another instruction's index. */
    uint8_t operand;
    /* Where control or the result goes: a jump target, a destination text
       register, or for an integer binary, the side the constant takes. */
    uint8_t target;
    uint8_t row;
} sxml_register_instruction;

typedef struct sxml_register_field {
    sxml_name_identifier child;
    /* Zero for the child's string value. */
    sxml_name_identifier attribute;
} sxml_register_field;

enum {
    SXML_REGISTER_MAX_TEXT = 8,
    SXML_REGISTER_CURSOR_COUNT = 2,
    SXML_REGISTER_ROW_COUNT = 2,
    SXML_REGISTER_MAX_PARTS = 16,
    SXML_REGISTER_MAX_INSTRUCTIONS = 32,
    SXML_REGISTER_MAX_WITNESS_PREFIX = 4096,
};

typedef struct sxml_register_part {
    /* A literal comes from the unit's retained constant pool. */
    sxml_byte_view literal;
    uint8_t text_register;
    bool reads_register;
} sxml_register_part;

typedef enum sxml_register_reduction {
    SXML_REGISTER_COUNT,
    SXML_REGISTER_EXISTS,
    SXML_REGISTER_EMPTY,
    SXML_REGISTER_SUM,
    SXML_REGISTER_DISTINCT,
    SXML_REGISTER_APPEND_MAP,
    SXML_REGISTER_STRING_LENGTH,
    SXML_REGISTER_STRING_CONTAINS,
    SXML_REGISTER_CHILD_COUNT_REPORT,
    SXML_REGISTER_FILTERED_PREFIX,
} sxml_register_reduction;

typedef enum sxml_register_cardinality_source {
    SXML_REGISTER_CARDINALITY_NONE,
    SXML_REGISTER_CARDINALITY_MAP_ENTRIES,
    SXML_REGISTER_CARDINALITY_MAP_ITEMS,
    SXML_REGISTER_CARDINALITY_ARRAY_ITEMS,
    SXML_REGISTER_CARDINALITY_LOOKUP_ITEMS,
} sxml_register_cardinality_source;

typedef struct sxml_register_plan {
    struct sxml_register_plan *next;
    sxml_register_reduction reduction;
    sxml_register_cardinality_source cardinality_source;
    sxml_ir_expression_index entry;
    sxml_forward_path path;
    sxml_forward_path inner_path;
    sxml_name_identifier indexed_element;
    sxml_name_identifier indexed_attribute;
    sxml_byte_view indexed_value;
    sxml_ir_atom input_rows;
    sxml_ir_atom integer_operand;
    sxml_ir_expression_index scalar_body;
    sxml_ir_focus scalar_focus;
    sxml_ir_atom indexed_array;
    sxml_ir_atom membership_map;
    bool keeps_present;
    sxml_ir_atom base_map;
    bool may_consume_base;
    /* No atom means the hoisted value is true(). */
    sxml_ir_atom entry_value;
    /* When set, bind the scalar result and enter the remaining IR. */
    sxml_ir_slot result_slot;
    sxml_ir_expression_index continuation;
    sxml_register_field group_key;
    sxml_register_field fields[SXML_REGISTER_MAX_TEXT];
    sxml_register_part parts[SXML_REGISTER_MAX_PARTS];
    sxml_byte_view separator;
    uint64_t minimum;
    uint8_t field_count;
    uint8_t part_count;
    uint8_t instruction_count;
    sxml_register_instruction instructions[SXML_REGISTER_MAX_INSTRUCTIONS];
} sxml_register_plan;

bool sxml_register_plan_verify(const sxml_register_plan *plan);

SXML_NODISCARD sxml_status sxml_ir_compile_register_plan(sxml_ir_unit *unit);

/* An expression to describe as a forward path from the input slot. */
typedef struct sxml_forward_path_expression {
    sxml_ir_expression_index expression;
    sxml_ir_slot input;
} sxml_forward_path_expression;

bool sxml_ir_describe_forward_path(const sxml_ir_unit *unit, sxml_forward_path_expression source,
                                   sxml_forward_path *path);

SXML_NODISCARD sxml_status sxml_register_plan_write(
    const sxml_ir_unit *unit, sxml_memory_view output, size_t *byte_count);

/* Keeps a reference to the path given to sxml_register_path_open, which
   must outlive every resume. */
typedef struct sxml_register_path_producer {
    sxml_named_axis_cursor levels[SXML_FORWARD_PATH_MAX_STEPS];
    size_t depth;
    const sxml_forward_path *path;
} sxml_register_path_producer;

void sxml_register_path_open(sxml_register_path_producer *producer, sxml_node_reference root,
                             const sxml_forward_path *path);
/* Adds the nodes it examines to examined, which may be NULL. */
bool sxml_register_path_resume(sxml_register_path_producer *producer, sxml_node_reference *row,
                               uint64_t *examined);

bool sxml_ir_describe_path_producer(const sxml_ir_unit *unit, sxml_ir_expression_index index,
                                    sxml_forward_path *path);

struct sxml_dynamic_context;

/* What a register run produced. When handled is false the plan declined,
   result is untouched, and the caller runs the original IR. */
typedef struct sxml_register_outcome {
    bool handled;
    sxml_sequence result;
} sxml_register_outcome;

/* A plan over a tree. The caller still owns the input tree. */
typedef struct sxml_register_tree_request {
    const sxml_register_plan *plan;
    sxml_node_reference root;
    /* The rows of a join; empty for the other plans. */
    sxml_sequence input;
} sxml_register_tree_request;

/* Declines before publishing any result if the runtime data needs the
   original evaluator. */
SXML_NODISCARD sxml_status sxml_register_plan_run(
    struct sxml_dynamic_context *context, const sxml_register_tree_request *request,
    sxml_register_outcome *outcome);

SXML_NODISCARD sxml_status sxml_register_child_count_report_run(
    struct sxml_dynamic_context *context, const sxml_register_tree_request *request,
    sxml_register_outcome *outcome);

SXML_NODISCARD sxml_status sxml_register_filtered_prefix_run(
    struct sxml_dynamic_context *context, const sxml_register_tree_request *request,
    sxml_register_outcome *outcome);

typedef struct sxml_register_integer_request {
    const sxml_register_plan *plan;
    sxml_sequence values;
    /* A non-null tree reads the verified path in place of values. */
    sxml_node_reference root;
    int64_t operand;
} sxml_register_integer_request;

SXML_NODISCARD sxml_status sxml_register_integer_plan_run(
    struct sxml_dynamic_context *context, const sxml_register_integer_request *request,
    sxml_register_outcome *outcome);

typedef struct sxml_register_distinct_request {
    const sxml_register_plan *plan;
    sxml_sequence indexes;
    sxml_item array;
    sxml_item membership;
} sxml_register_distinct_request;

SXML_NODISCARD sxml_status sxml_register_distinct_plan_run(
    struct sxml_dynamic_context *context, const sxml_register_distinct_request *request,
    sxml_register_outcome *outcome);

typedef struct sxml_register_append_inputs {
    sxml_item base;
    sxml_sequence keys;
    sxml_sequence value;
    /* Owned frame slot proven dead after a successful append. */
    sxml_sequence *movable_base;
} sxml_register_append_inputs;

SXML_NODISCARD sxml_status sxml_register_append_plan_run(
    struct sxml_dynamic_context *context, const sxml_register_append_inputs *inputs,
    sxml_register_outcome *outcome);

typedef struct sxml_register_cardinality_request {
    const sxml_register_plan *plan;
    sxml_item collection;
} sxml_register_cardinality_request;

SXML_NODISCARD sxml_status sxml_register_cardinality_plan_run(
    struct sxml_dynamic_context *context, const sxml_register_cardinality_request *request,
    sxml_register_outcome *outcome);
