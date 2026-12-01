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
} sxml_register_opcode;

typedef struct sxml_register_instruction {
    sxml_register_opcode opcode;
    uint8_t a;
    uint8_t b;
} sxml_register_instruction;

typedef struct sxml_register_field {
    sxml_name_identifier child;
    /* Zero for the child's string value. */
    sxml_name_identifier attribute;
} sxml_register_field;

enum { SXML_REGISTER_REPORT_INSTRUCTION_COUNT = 11 };

typedef struct sxml_register_plan {
    sxml_ir_expression_index entry;
    const sxml_forward_path *path;
    sxml_register_field fields[3];
    uint64_t minimum;
    sxml_register_instruction instructions[SXML_REGISTER_REPORT_INSTRUCTION_COUNT];
} sxml_register_plan;

void sxml_ir_compile_register_plan(sxml_ir_unit *unit);

bool sxml_ir_describe_forward_path(const sxml_ir_unit *unit, sxml_ir_expression_index index,
                                   sxml_ir_slot input, sxml_forward_path *path);

SXML_NODISCARD sxml_status sxml_register_plan_write(
    const sxml_ir_unit *unit, sxml_memory_view output, size_t *byte_count);

struct sxml_dynamic_context;

/* Declines before publishing any result if the runtime data needs the
   original evaluator. The caller still owns the input tree. */
SXML_NODISCARD sxml_status sxml_register_plan_run(
    struct sxml_dynamic_context *context, const sxml_register_plan *plan,
    sxml_node_reference root, bool *handled, sxml_sequence *result);
