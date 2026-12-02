#pragma once

#include "ir_internal.h"
#include "text_form_internal.h"

enum {
    SXML_SCALAR_MAX_SLOTS = 24,
    SXML_SCALAR_MAX_PARAMETERS = 4,
    SXML_SCALAR_MAX_CAPTURES = 4,
    SXML_SCALAR_MAX_INSTRUCTIONS = 64,
};

typedef enum sxml_scalar_opcode {
    SXML_SCALAR_COPY,
    SXML_SCALAR_CHECK_INTEGER,
    SXML_SCALAR_CHECK_BOOLEAN,
    SXML_SCALAR_CAST_ATTRIBUTE,
    SXML_SCALAR_ARITHMETIC,
    SXML_SCALAR_COMPARE,
    SXML_SCALAR_BRANCH_FALSE,
    SXML_SCALAR_JUMP,
    SXML_SCALAR_SUM_CHILDREN,
    SXML_SCALAR_RESTART,
    SXML_SCALAR_RETURN,
    SXML_SCALAR_CALL,
} sxml_scalar_opcode;

typedef struct sxml_scalar_instruction {
    sxml_scalar_opcode opcode;
    uint8_t output;
    uint8_t left;
    uint8_t right;
    uint8_t operation;
    union {
        sxml_name_identifier name;
        sxml_ir_function_index function;
        uint8_t arguments[SXML_SCALAR_MAX_PARAMETERS];
        /* A compare can consume its following branch in single-row execution.
           The branch remains in the program for range and batch analysis. */
        uint8_t comparison_false_target;
    } operand;
} sxml_scalar_instruction;

typedef struct sxml_scalar_plan {
    uint8_t instruction_count;
    uint8_t first_constant;
    uint8_t constant_count;
    uint8_t maximum_inline_depth;
    bool scans_tree;
    bool preserves_call_depth;
    bool has_branches;
    bool restarts;
    uint16_t helper_cost;
    uint32_t constant_booleans;
    uint32_t promoted_constants;
    /* A packed array of int64_t constants follows the instructions. */
    sxml_scalar_instruction instructions[];
} sxml_scalar_plan;

typedef struct sxml_scalar_range_request {
    int64_t first;
    int64_t last;
    int64_t input_modulus;
    uint64_t count;
    const int64_t *fixed_values;
    uint32_t fixed_slots;
    bool passes_position;
} sxml_scalar_range_request;

typedef struct sxml_scalar_range_span {
    uint64_t start;
    uint64_t count;
    uint64_t stride;
} sxml_scalar_range_span;

typedef struct sxml_scalar_range_selection {
    sxml_scalar_range_span spans[2];
    size_t count;
} sxml_scalar_range_selection;

/* After the scalar type check, proves a Boolean program selects at most
   two disjoint spans with constant stride, in input order. */
bool sxml_scalar_select_range(const sxml_scalar_plan *plan,
                              const sxml_scalar_range_request *request,
                              sxml_scalar_range_selection *selection);

/* Returns the affine numerator of an integer projection and its optional modulus. */
bool sxml_scalar_project_range(const sxml_scalar_plan *plan,
                               const sxml_scalar_range_request *request,
                               int64_t *first, int64_t *step, int64_t *modulus);

/* One bit per straight-line arithmetic instruction whose operands and
   result are safe for the machine operation throughout the input range. */
uint64_t sxml_scalar_prove_inline_arithmetic(const sxml_scalar_plan *plan,
                                            const sxml_scalar_range_request *request);

/* Proves and sums a degree-three-or-less integer polynomial over a range. */
bool sxml_scalar_sum_polynomial(const sxml_scalar_plan *plan, const sxml_scalar_range_request *request,
                                int64_t *sum);

SXML_NODISCARD sxml_status sxml_compile_scalar_functions(sxml_ir_unit *unit);

typedef enum sxml_scalar_loop_operation {
    SXML_SCALAR_LOOP_MAP,
    SXML_SCALAR_LOOP_SUM,
    SXML_SCALAR_LOOP_FILTER,
    SXML_SCALAR_LOOP_SOME,
    SXML_SCALAR_LOOP_EVERY,
} sxml_scalar_loop_operation;

typedef struct sxml_scalar_loop_request {
    sxml_scalar_loop_operation operation;
    sxml_sequence input;
    sxml_ir_focus focus;
    sxml_ir_expression_index body;
    bool maps_doubles;
} sxml_scalar_loop_request;

typedef struct sxml_scalar_loop_capture {
    sxml_ir_atom source;
    uint8_t register_index;
} sxml_scalar_loop_capture;

typedef struct sxml_scalar_loop_captures {
    sxml_scalar_loop_capture bindings[SXML_SCALAR_MAX_CAPTURES];
    uint8_t count;
} sxml_scalar_loop_captures;

SXML_NODISCARD sxml_status sxml_compile_scalar_loop(sxml_allocator allocator,
                                                    const sxml_ir_function *owner,
                                                    const sxml_scalar_loop_request *loop,
                                                    sxml_scalar_loop_captures *captures,
                                                    sxml_scalar_plan **plan);
bool sxml_describe_attribute_string_projection(const sxml_ir_function *owner,
                                                const sxml_scalar_loop_request *loop,
                                                sxml_name_identifier *name);
bool sxml_write_scalar_functions(const sxml_ir_unit *unit, sxml_text_form_writer *out);

typedef struct sxml_dynamic_context sxml_dynamic_context;
void sxml_scalar_loop_cache_release(sxml_dynamic_context *context);

/* Borrows an already evaluated atom without forcing deferred values. */
typedef bool (*sxml_scalar_capture_reader)(sxml_dynamic_context *context, sxml_ir_atom source,
                                          sxml_sequence *value);

typedef struct sxml_scalar_position_request {
    const sxml_ir_function *owner;
    sxml_ir_expression_index predicate;
    sxml_ir_focus focus;
    uint64_t size;
    sxml_scalar_capture_reader read_capture;
} sxml_scalar_position_request;

typedef struct sxml_scalar_position_outcome {
    bool handled;
    sxml_scalar_range_selection ranges;
} sxml_scalar_position_outcome;

SXML_NODISCARD sxml_status sxml_evaluate_scalar_positions(sxml_dynamic_context *context,
    const sxml_scalar_position_request *request, sxml_scalar_position_outcome *outcome);

typedef struct sxml_scalar_call {
    const sxml_ir_function *function;
    const sxml_sequence *arguments;
    sxml_sequence_view captures;
} sxml_scalar_call;

bool sxml_evaluate_scalar_function(sxml_dynamic_context *context, const sxml_scalar_call *call,
                                    sxml_sequence *result);

/* Tries a pure scalar callback on a stored sequence. On a miss, the
 * ordinary fold can start with the original input and accumulator. */
bool sxml_evaluate_scalar_fold_left(const sxml_function_call *call,
                                    sxml_sequence *result);
SXML_NODISCARD sxml_status sxml_evaluate_scalar_for_each(const sxml_function_call *call,
                                                        bool *handled, sxml_sequence *result);
SXML_NODISCARD sxml_status sxml_evaluate_scalar_filter(const sxml_function_call *call,
                                                       bool *handled, sxml_sequence *result);
SXML_NODISCARD sxml_status sxml_evaluate_scalar_quantifier(const sxml_function_call *call, bool every,
                                                           bool *handled, sxml_sequence *result);
SXML_NODISCARD sxml_status sxml_evaluate_scalar_loop(
    sxml_dynamic_context *context, const sxml_ir_function *owner, const sxml_scalar_loop_request *loop,
    sxml_scalar_capture_reader read_capture, sxml_sequence *result, bool *handled);
SXML_NODISCARD sxml_status sxml_evaluate_attribute_string_projection(
    sxml_dynamic_context *context, const sxml_ir_function *owner, const sxml_scalar_loop_request *loop,
    sxml_sequence *result, bool *handled);

typedef struct sxml_scalar_projection {
    sxml_sequence value;
    uint64_t steps;
} sxml_scalar_projection;

/* Projects stored integers with a pure callback (or the default identity).
   An empty value means no plan ran. The caller charges steps when it commits. */
SXML_NODISCARD sxml_status sxml_try_scalar_integer_projection(
    sxml_dynamic_context *context, sxml_sequence input, sxml_sequence action,
    sxml_scalar_projection *projection);
