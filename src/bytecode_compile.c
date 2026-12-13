#include "bytecode_internal.h"
#include "register_plan_internal.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/*
 * Iterative compiler from post-pass sxml_ir_unit to compact 8-byte linear
 * register bytecode (docs/BYTECODE.md, Task 5).
 *
 * Every IR function and every sub-expression region (MAP body, FILTER
 * predicate/index, QUANTIFIED condition, SORT keys, TRY_CATCH body/handlers/
 * finally, CONSTRUCT content, STREAM predicate/body/fold, MERGE body,
 * DEFER_BIND bound expression) is flattened into sequential instructions
 * inside its owning function's [first_pc, first_pc + instruction_count)
 * slice. Straight-line LET chains emit zero jumps; conditionals emit
 * backpatched JUMP_IF_FALSE / JUMP. Zero C recursion (D71).
 */

/* ----------------------------------------------------- Growable arrays */

typedef struct bytecode_array_grow {
    void **elements;
    uint32_t element_count;
    uint32_t *element_capacity;
    size_t element_size;
    size_t element_alignment;
} bytecode_array_grow;

static sxml_status grow_table(sxml_allocator allocator, const bytecode_array_grow *request) {
    if (request->element_count < *request->element_capacity) {
        return SXML_STATUS_OK;
    }
    const uint32_t current = *request->element_capacity;
    if (current > UINT32_MAX / 2U) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    const uint32_t next_capacity = current == 0 ? 1U : current * 2U;
    size_t byte_count = 0;
    sxml_status status = sxml_size_multiply(next_capacity, request->element_size, &byte_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    void *memory = NULL;
    status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){.byte_count = byte_count,
                                  .alignment = request->element_alignment},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (request->element_count > 0 && *request->elements != NULL) {
        memcpy(memory, *request->elements, (size_t)request->element_count * request->element_size);
    }
    sxml_allocator_release(allocator, *request->elements);
    *request->elements = memory;
    *request->element_capacity = next_capacity;
    return SXML_STATUS_OK;
}

#define SXML_BC_APPEND(compiler, array_field, stem, element_type, value_expr, out_index)           \
    do {                                                                                           \
        void *storage_memory = (compiler)->program->array_field;                                   \
        const sxml_status grow_status = grow_table(                                                \
            (compiler)->allocator,                                                                 \
            &(bytecode_array_grow){.elements = &storage_memory,                                    \
                                   .element_count = (compiler)->program->stem##_count,             \
                                   .element_capacity = &(compiler)->stem##_capacity,               \
                                   .element_size = sizeof(element_type),                           \
                                   .element_alignment = alignof(element_type)});                   \
        (compiler)->program->array_field = (element_type *)storage_memory;                         \
        if (grow_status != SXML_STATUS_OK) {                                                       \
            return grow_status;                                                                    \
        }                                                                                          \
        const uint32_t slot_index = (compiler)->program->stem##_count;                             \
        (compiler)->program->array_field[slot_index] = (value_expr);                               \
        (compiler)->program->stem##_count = slot_index + 1U;                                       \
        *(out_index) = slot_index;                                                                 \
    } while (0)

/* ----------------------------------------------------- Compiler state */

typedef enum compile_action_kind {
    SXML_COMPILE_ACTION_EMIT_EXPRESSION,
    SXML_COMPILE_ACTION_PATCH_BRANCH_SLOT,
    SXML_COMPILE_ACTION_PATCH_BRANCH_ATOM,
    SXML_COMPILE_ACTION_EMIT_JOIN_JUMP,
    SXML_COMPILE_ACTION_PATCH_JOIN_JUMP,
    SXML_COMPILE_ACTION_PATCH_PLAN_SKIP,
} compile_action_kind;

typedef struct compile_action {
    compile_action_kind kind;
    sxml_ir_expression_index expression;
    uint16_t destination;
    uint8_t flags;
    uint32_t patch_index;
} compile_action;

typedef enum region_patch_kind {
    SXML_REGION_PATCH_MAP_BODY,
    SXML_REGION_PATCH_FILTER_PREDICATE,
    SXML_REGION_PATCH_FILTER_INDEX_KEY,
    SXML_REGION_PATCH_FILTER_INDEX_PROBE,
    SXML_REGION_PATCH_QUANTIFIED_CONDITION,
    SXML_REGION_PATCH_SORT_KEY,
    SXML_REGION_PATCH_TRY_BODY,
    SXML_REGION_PATCH_TRY_FINALLY,
    SXML_REGION_PATCH_CATCH_HANDLER,
    SXML_REGION_PATCH_NODE_CONTENT,
    SXML_REGION_PATCH_STREAM_PREDICATE,
    SXML_REGION_PATCH_STREAM_BODY,
    SXML_REGION_PATCH_MERGE_ORDER,
    SXML_REGION_PATCH_MERGE_BODY,
    SXML_REGION_PATCH_DEFER_BOUND,
} region_patch_kind;

typedef struct pending_region {
    region_patch_kind patch_kind;
    uint32_t descriptor_index;
    sxml_ir_expression_index expression;
} pending_region;

typedef enum pc_patch_kind {
    SXML_PC_PATCH_SWITCH_DEFAULT,
    SXML_PC_PATCH_SWITCH_CASE,
    SXML_PC_PATCH_PLAN_FORWARD_CONTINUATION,
    SXML_PC_PATCH_PLAN_REGISTER_CONTINUATION,
} pc_patch_kind;

typedef struct pending_switch_patch {
    pc_patch_kind kind;
    uint32_t descriptor_index;
    uint32_t case_offset;
    sxml_ir_expression_index target_expression;
} pending_switch_patch;

typedef struct bytecode_compiler {
    const sxml_ir_unit *unit;
    sxml_allocator allocator;
    sxml_bytecode_program *program;

    /* Per-table capacities. */
    uint32_t instruction_capacity;
    uint32_t span_capacity;
    uint32_t branch_capacity;
    uint32_t switch_capacity;
    uint32_t switch_case_capacity;
    uint32_t atom_list_capacity;
    uint32_t binary_capacity;
    uint32_t lookup_capacity;
    uint32_t step_capacity;
    uint32_t cast_capacity;
    uint32_t type_test_capacity;
    uint32_t coercion_capacity;
    uint32_t map_constructor_capacity;
    uint32_t array_constructor_capacity;
    uint32_t function_reference_capacity;
    uint32_t raise_capacity;
    uint32_t static_call_capacity;
    uint32_t dynamic_call_capacity;
    uint32_t map_capacity;
    uint32_t filter_capacity;
    uint32_t quantified_capacity;
    uint32_t sort_capacity;
    uint32_t sort_key_capacity;
    uint32_t try_catch_capacity;
    uint32_t catch_clause_capacity;
    uint32_t node_capacity;
    uint32_t apply_template_capacity;
    uint32_t stream_capacity;
    uint32_t merge_capacity;
    uint32_t merge_stream_capacity;
    uint32_t defer_capacity;
    uint32_t plan_hook_capacity;

    /* Explicit work stack (zero C recursion). */
    compile_action *actions;
    uint32_t action_count;
    uint32_t action_capacity;

    /* Join-jump PC holders for non-tail conditionals. */
    uint32_t *join_jump_pcs;
    uint32_t join_jump_count;
    uint32_t join_jump_capacity;

    /* Sub-expression regions queued within the current function. */
    pending_region *regions;
    uint32_t region_count;
    uint32_t region_capacity;

    /* Pending SWITCH_ELEMENT backpatches within the current function. */
    pending_switch_patch *switch_patches;
    uint32_t switch_patch_count;
    uint32_t switch_patch_capacity;

    /* Per-expression emitted PC & function stamp (length = unit->expression_count). */
    uint32_t *expression_pcs;
    uint32_t *expression_stamps;
    uint32_t current_stamp;
    uint32_t current_function_module;
} bytecode_compiler;

static sxml_status push_action(bytecode_compiler *compiler, compile_action action) {
    void *storage = compiler->actions;
    const sxml_status status = grow_table(
        compiler->allocator,
        &(bytecode_array_grow){.elements = &storage,
                               .element_count = compiler->action_count,
                               .element_capacity = &compiler->action_capacity,
                               .element_size = sizeof(compile_action),
                               .element_alignment = alignof(compile_action)});
    compiler->actions = (compile_action *)storage;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    compiler->actions[compiler->action_count] = action;
    compiler->action_count += 1U;
    return SXML_STATUS_OK;
}

static sxml_status allocate_join_slot(bytecode_compiler *compiler, uint32_t *slot_index) {
    void *storage = compiler->join_jump_pcs;
    const sxml_status status = grow_table(
        compiler->allocator,
        &(bytecode_array_grow){.elements = &storage,
                               .element_count = compiler->join_jump_count,
                               .element_capacity = &compiler->join_jump_capacity,
                               .element_size = sizeof(uint32_t),
                               .element_alignment = alignof(uint32_t)});
    compiler->join_jump_pcs = (uint32_t *)storage;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *slot_index = compiler->join_jump_count;
    compiler->join_jump_pcs[*slot_index] = 0U;
    compiler->join_jump_count += 1U;
    return SXML_STATUS_OK;
}

static sxml_status queue_region(bytecode_compiler *compiler, pending_region region) {
    if (region.expression.value == 0) {
        return SXML_STATUS_OK;
    }
    void *storage = compiler->regions;
    const sxml_status status = grow_table(
        compiler->allocator,
        &(bytecode_array_grow){.elements = &storage,
                               .element_count = compiler->region_count,
                               .element_capacity = &compiler->region_capacity,
                               .element_size = sizeof(pending_region),
                               .element_alignment = alignof(pending_region)});
    compiler->regions = (pending_region *)storage;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    compiler->regions[compiler->region_count] = region;
    compiler->region_count += 1U;
    return SXML_STATUS_OK;
}

static sxml_status queue_switch_patch(bytecode_compiler *compiler, pending_switch_patch patch) {
    void *storage = compiler->switch_patches;
    const sxml_status status = grow_table(
        compiler->allocator,
        &(bytecode_array_grow){.elements = &storage,
                               .element_count = compiler->switch_patch_count,
                               .element_capacity = &compiler->switch_patch_capacity,
                               .element_size = sizeof(pending_switch_patch),
                               .element_alignment = alignof(pending_switch_patch)});
    compiler->switch_patches = (pending_switch_patch *)storage;
    if (status != SXML_STATUS_OK) {
        return status;
    }
    compiler->switch_patches[compiler->switch_patch_count] = patch;
    compiler->switch_patch_count += 1U;
    return SXML_STATUS_OK;
}

static sxml_status record_span(bytecode_compiler *compiler, uint32_t instruction_number,
                               const sxml_ir_expression *expression) {
    const sxml_ir_source_span span = expression->source_span;
    if (span.line_number == 0) {
        return SXML_STATUS_OK;
    }
    uint32_t module_number = compiler->current_function_module;
    if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_STATIC_CALL &&
        expression->static_call.module_number != 0 &&
        expression->static_call.module_number < compiler->unit->module_count) {
        module_number = expression->static_call.module_number;
    } else if (((expression->expression_kind >= SXML_IR_EXPRESSION_KIND_DOCUMENT_CONSTRUCTOR &&
                 expression->expression_kind <=
                     SXML_IR_EXPRESSION_KIND_PROCESSING_INSTRUCTION_CONSTRUCTOR) ||
                expression->expression_kind == SXML_IR_EXPRESSION_KIND_SHALLOW_COPY) &&
               expression->node_construction.module_number != 0 &&
               expression->node_construction.module_number < compiler->unit->module_count) {
        module_number = expression->node_construction.module_number;
    }
    /* Never emit two span entries with the same pc (keep the latest/most
       specific span for that instruction). */
    if (compiler->program->span_count > 0 &&
        compiler->program->spans[compiler->program->span_count - 1U].pc == instruction_number) {
        compiler->program->spans[compiler->program->span_count - 1U] = (sxml_bytecode_span_entry){
            .pc = instruction_number, .module_number = module_number, .source_span = span};
    } else {
        uint32_t ignored = 0;
        const sxml_bytecode_span_entry entry = {
            .pc = instruction_number, .module_number = module_number, .source_span = span};
        SXML_BC_APPEND(compiler, spans, span, sxml_bytecode_span_entry, entry, &ignored);
    }
    return SXML_STATUS_OK;
}

static sxml_status emit_instruction(bytecode_compiler *compiler,
                                    sxml_bytecode_instruction instruction, uint32_t *emitted_pc) {
    uint32_t instruction_number = 0;
    SXML_BC_APPEND(compiler, instructions, instruction, sxml_bytecode_instruction,
                   instruction, &instruction_number);
    if (emitted_pc != NULL) {
        *emitted_pc = instruction_number;
    }
    return SXML_STATUS_OK;
}

/* ----------------------------------------------------- Stream helper */

/* Allocates a 1-based stream descriptor chain for a STREAM expression (and
   any child STREAM chain inside stream.body, used by MERGE). Iterative. */
static sxml_status compile_stream_chain(bytecode_compiler *compiler,
                                        sxml_ir_expression_index root_expression,
                                        uint32_t *root_stream_index) {
    *root_stream_index = 0;
    uint32_t previous_stream_index = 0;
    sxml_ir_expression_index current_index = root_expression;
    while (current_index.value != 0) {
        const sxml_ir_expression *expression =
            sxml_ir_unit_get_expression(compiler->unit, current_index);
        if (expression->expression_kind != SXML_IR_EXPRESSION_KIND_STREAM) {
            break;
        }
        /* Reserve stream index 0 as sentinel ("no child stream") lazily so
           non-streaming units allocate no stream table. */
        if (compiler->program->stream_count == 0) {
            uint32_t sentinel_index = 0;
            const sxml_bytecode_stream sentinel = {0};
            SXML_BC_APPEND(compiler, streams, stream, sxml_bytecode_stream, sentinel,
                           &sentinel_index);
            (void)sentinel_index;
        }
        uint32_t stream_index = 0;
        const sxml_bytecode_stream descriptor = {.stream = expression->stream,
                                                 .predicate_pc = 0,
                                                 .body_pc = 0,
                                                 .child_stream_index = 0};
        SXML_BC_APPEND(compiler, streams, stream, sxml_bytecode_stream, descriptor,
                       &stream_index);
        if (*root_stream_index == 0) {
            *root_stream_index = stream_index;
        }
        if (previous_stream_index != 0) {
            compiler->program->streams[previous_stream_index].child_stream_index = stream_index;
        }
        sxml_status status = queue_region(
            compiler, (pending_region){.patch_kind = SXML_REGION_PATCH_STREAM_PREDICATE,
                                       .descriptor_index = stream_index,
                                       .expression = expression->stream.predicate});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const sxml_ir_expression_index body_index = expression->stream.body;
        if (body_index.value != 0 &&
            sxml_ir_unit_get_expression(compiler->unit, body_index)->expression_kind ==
                SXML_IR_EXPRESSION_KIND_STREAM) {
            /* Also compile body_index as a region in case direct STREAM execution
               pushes stream.body normally. */
            status = queue_region(compiler,
                                  (pending_region){.patch_kind = SXML_REGION_PATCH_STREAM_BODY,
                                                   .descriptor_index = stream_index,
                                                   .expression = body_index});
            if (status != SXML_STATUS_OK) {
                return status;
            }
            previous_stream_index = stream_index;
            current_index = body_index;
        } else {
            status = queue_region(compiler,
                                  (pending_region){.patch_kind = SXML_REGION_PATCH_STREAM_BODY,
                                                   .descriptor_index = stream_index,
                                                   .expression = body_index});
            if (status != SXML_STATUS_OK) {
                return status;
            }
            break;
        }
    }
    return SXML_STATUS_OK;
}

/* Precomputes whether a path MAP's body is navigational (XPath 4.0, 4.7.3). */
enum { SXML_BYTECODE_NAVIGATION_TABLE_SIZE = 32 };

typedef struct navigation_binding {
    sxml_ir_slot slot;
    sxml_ir_expression_index expression;
} navigation_binding;

typedef struct navigation_analysis {
    const sxml_ir_unit *unit;
    sxml_ir_slot focus_slot;
    navigation_binding bindings[SXML_BYTECODE_NAVIGATION_TABLE_SIZE];
    size_t binding_count;
    sxml_ir_expression_index pending[SXML_BYTECODE_NAVIGATION_TABLE_SIZE];
    size_t pending_count;
    bool is_navigational;
    bool is_overflowed;
} navigation_analysis;

static void navigation_push(navigation_analysis *analysis, sxml_ir_expression_index expression) {
    if (analysis->pending_count == SXML_BYTECODE_NAVIGATION_TABLE_SIZE) {
        analysis->is_overflowed = true;
        return;
    }
    analysis->pending[analysis->pending_count] = expression;
    analysis->pending_count += 1U;
}

static void navigation_follow_atom(navigation_analysis *analysis, sxml_ir_atom atom) {
    if (atom.atom_kind == SXML_IR_ATOM_KIND_SLOT) {
        if (analysis->focus_slot.value != 0 && atom.slot.value == analysis->focus_slot.value) {
            return;
        }
        for (size_t binding_index = 0; binding_index < analysis->binding_count;
             binding_index += 1U) {
            if (analysis->bindings[binding_index].slot.value == atom.slot.value) {
                navigation_push(analysis, analysis->bindings[binding_index].expression);
                return;
            }
        }
    }
    analysis->is_navigational = false;
}

static void navigation_step(navigation_analysis *analysis, const sxml_ir_expression *expression) {
    const sxml_ir_expression_kind kind = expression->expression_kind;
    if (kind == SXML_IR_EXPRESSION_KIND_STEP ||
        kind == SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER) {
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_MAP) {
        if ((expression->map.flags & (SXML_IR_MAP_REQUIRES_NODES | SXML_IR_MAP_IS_AXIS_STEP)) ==
            0) {
            analysis->is_navigational = false;
        }
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_STATIC_CALL) {
        const sxml_ir_function_target target = expression->static_call.target;
        if (target.target_kind != SXML_IR_FUNCTION_TARGET_KIND_NATIVE ||
            !sxml_byte_view_equals(target.native_function->local_name,
                                   SXML_BYTE_VIEW_FROM_LITERAL("root"))) {
            analysis->is_navigational = false;
        }
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_ATOM) {
        navigation_follow_atom(analysis, expression->atom);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_LET) {
        if (analysis->binding_count == SXML_BYTECODE_NAVIGATION_TABLE_SIZE) {
            analysis->is_overflowed = true;
            return;
        }
        analysis->bindings[analysis->binding_count] =
            (navigation_binding){.slot = expression->let.variable,
                                 .expression = expression->let.bound_expression};
        analysis->binding_count += 1U;
        navigation_push(analysis, expression->let.body);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_CONDITIONAL) {
        navigation_push(analysis, expression->conditional.then_branch);
        navigation_push(analysis, expression->conditional.else_branch);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_FILTER) {
        navigation_follow_atom(analysis, expression->filter.input);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_TREAT) {
        navigation_follow_atom(analysis, expression->type_test.value);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_BINARY &&
        (expression->binary.operator == SXML_IR_BINARY_OPERATOR_UNION ||
         expression->binary.operator == SXML_IR_BINARY_OPERATOR_INTERSECT ||
         expression->binary.operator == SXML_IR_BINARY_OPERATOR_EXCEPT)) {
        navigation_follow_atom(analysis, expression->binary.left_operand);
        navigation_follow_atom(analysis, expression->binary.right_operand);
        return;
    }
    if (kind == SXML_IR_EXPRESSION_KIND_SEQUENCE) {
        const sxml_ir_atom_view parts = sxml_ir_unit_get_atoms(analysis->unit, expression->sequence);
        for (size_t part_index = 0; part_index < parts.atom_count; part_index += 1U) {
            navigation_follow_atom(analysis, parts.atoms[part_index]);
        }
        return;
    }
    analysis->is_navigational = false;
}

static bool ir_map_body_is_navigational(const sxml_ir_unit *unit, const sxml_ir_map *map) {
    navigation_analysis analysis = {.unit = unit,
                                    .focus_slot = map->focus.context_value,
                                    .binding_count = 0,
                                    .pending_count = 0,
                                    .is_navigational = true,
                                    .is_overflowed = false};
    navigation_push(&analysis, map->body);
    while (analysis.pending_count > 0 && analysis.is_navigational && !analysis.is_overflowed) {
        analysis.pending_count -= 1U;
        navigation_step(&analysis,
                        sxml_ir_unit_get_expression(unit, analysis.pending[analysis.pending_count]));
    }
    return analysis.is_navigational || analysis.is_overflowed;
}

/* True when expression is a LET/GLOBAL_READ chain ending in a resumable
   native producer that yields items (mirrors sxml_deferred_producer_can_yield). */
static bool ir_deferred_producer_can_yield(const sxml_ir_unit *unit,
                                           sxml_ir_expression_index index) {
    for (uint32_t guard = 0; guard < unit->expression_count && index.value != 0; guard += 1U) {
        const sxml_ir_expression *expression = sxml_ir_unit_get_expression(unit, index);
        if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_LET) {
            index = expression->let.body;
        } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_GLOBAL_READ) {
            index = expression->global_read.body;
        } else if (expression->expression_kind == SXML_IR_EXPRESSION_KIND_STATIC_CALL &&
                   expression->static_call.target.target_kind ==
                       SXML_IR_FUNCTION_TARGET_KIND_NATIVE) {
            const sxml_native_function *row = expression->static_call.target.native_function;
            return row != NULL && row->resumable_body != NULL &&
                   row->resumable_body->produces_items;
        } else {
            return false;
        }
    }
    return false;
}

/* ----------------------------------------------------- Emit one IR node */

static sxml_status emit_expression_action(bytecode_compiler *compiler, compile_action action) {
    const sxml_ir_unit *unit = compiler->unit;
    const sxml_ir_expression_index expr_index = action.expression;
    const sxml_ir_expression *expression = sxml_ir_unit_get_expression(unit, expr_index);
    const uint16_t destination = action.destination;
    const uint8_t flags = action.flags;

    /* Record this expression's entry PC for SWITCH_ELEMENT resolution. */
    const uint32_t entry_pc = compiler->program->instruction_count;
    if (expr_index.value < unit->expression_count &&
        compiler->expression_stamps[expr_index.value] != compiler->current_stamp) {
        compiler->expression_stamps[expr_index.value] = compiler->current_stamp;
        compiler->expression_pcs[expr_index.value] = entry_pc;
    }

    sxml_status status = record_span(compiler, entry_pc, expression);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    /* Emit compile-time physical plan hook if present on this expression. */
    const bool has_register_plan = expression->register_plan != NULL &&
                                   expr_index.value == expression->register_plan->entry.value;
    const bool has_forward_path = expression->forward_path != NULL;
    const bool has_attribute_lookup = expression->attribute_lookup != NULL;
    const bool has_physical_plan =
        has_register_plan || has_forward_path || has_attribute_lookup;
    if (has_physical_plan) {
        uint32_t hook_index = 0;
        const sxml_bytecode_plan_hook hook = {.source_expression = expr_index,
                                              .skip_pc = 0,
                                              .forward_continuation_pc = 0,
                                              .register_continuation_pc = 0};
        SXML_BC_APPEND(compiler, plan_hooks, plan_hook, sxml_bytecode_plan_hook, hook,
                       &hook_index);
        if (has_forward_path && expression->forward_path->continuation.value != 0) {
            status = queue_switch_patch(
                compiler,
                (pending_switch_patch){.kind = SXML_PC_PATCH_PLAN_FORWARD_CONTINUATION,
                                       .descriptor_index = hook_index,
                                       .case_offset = 0,
                                       .target_expression = expression->forward_path->continuation});
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        if (has_register_plan && expression->register_plan->continuation.value != 0) {
            status = queue_switch_patch(
                compiler,
                (pending_switch_patch){
                    .kind = SXML_PC_PATCH_PLAN_REGISTER_CONTINUATION,
                    .descriptor_index = hook_index,
                    .case_offset = 0,
                    .target_expression = expression->register_plan->continuation});
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        status = emit_instruction(compiler,
                                  (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_TRY_PLAN,
                                                              .flags = flags,
                                                              .destination = destination,
                                                              .operand = hook_index},
                                  NULL);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        status = push_action(compiler, (compile_action){.kind = SXML_COMPILE_ACTION_PATCH_PLAN_SKIP,
                                                        .patch_index = hook_index});
        if (status != SXML_STATUS_OK) {
            return status;
        }
        status = record_span(compiler, compiler->program->instruction_count, expression);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }

    /* Remove SXML_BYTECODE_CHECK_DEFERRED: deferred_input is stored directly
       on STATIC_CALL and FILTER descriptors (the only valid carriers). */

    switch (expression->expression_kind) {
    case SXML_IR_EXPRESSION_KIND_NONE:
    case SXML_IR_EXPRESSION_KIND_COUNT:
        return SXML_STATUS_INVALID_ARGUMENT;

    case SXML_IR_EXPRESSION_KIND_LET: {
        const sxml_ir_let *let = &expression->let;
        if (let->named_dispatch != NULL && destination == 0) {
            const sxml_ir_named_dispatch *dispatch = let->named_dispatch;
            const uint32_t first_case = compiler->program->switch_case_count;
            for (size_t case_index = 0; case_index < dispatch->case_count; case_index += 1U) {
                uint32_t ignored = 0;
                const sxml_bytecode_switch_case entry = {.name = dispatch->cases[case_index].name,
                                                         .target_pc = 0};
                SXML_BC_APPEND(compiler, switch_cases, switch_case,
                               sxml_bytecode_switch_case, entry, &ignored);
            }
            uint32_t switch_index = 0;
            const sxml_bytecode_switch switch_descriptor = {
                .input = dispatch->input,
                .default_pc = 0,
                .first_case_index = first_case,
                .case_count = (uint32_t)dispatch->case_count};
            SXML_BC_APPEND(compiler, switches, switch, sxml_bytecode_switch,
                           switch_descriptor, &switch_index);
            status = emit_instruction(
                compiler,
                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_SWITCH_ELEMENT,
                                            .flags = 0,
                                            .destination = 0,
                                            .operand = switch_index},
                NULL);
            if (status == SXML_STATUS_OK) {
                status = queue_switch_patch(
                    compiler, (pending_switch_patch){.kind = SXML_PC_PATCH_SWITCH_DEFAULT,
                                                     .descriptor_index = switch_index,
                                                     .case_offset = 0,
                                                     .target_expression = dispatch->default_branch});
            }
            for (size_t case_index = 0; status == SXML_STATUS_OK && case_index < dispatch->case_count;
                 case_index += 1U) {
                status = queue_switch_patch(
                    compiler,
                    (pending_switch_patch){.kind = SXML_PC_PATCH_SWITCH_CASE,
                                           .descriptor_index = switch_index,
                                           .case_offset = (uint32_t)case_index,
                                           .target_expression = dispatch->cases[case_index].branch});
            }
            if (status != SXML_STATUS_OK) {
                return status;
            }
            status = record_span(compiler, compiler->program->instruction_count, expression);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        if (let->is_deferred) {
            if (let->variable.value == 0 || let->variable.value > UINT16_MAX) {
                return SXML_STATUS_LIMIT_EXCEEDED;
            }
            const sxml_ir_expression *bound =
                sxml_ir_unit_get_expression(unit, let->bound_expression);
            uint32_t defer_index = 0;
            const sxml_bytecode_defer defer_descriptor = {
                .bound_pc = 0,
                .item_demand = bound->item_demand,
                .has_single_reader = let->has_single_reader,
                .producer_can_yield = ir_deferred_producer_can_yield(unit, let->bound_expression),
                .source_expression = let->bound_expression};
            SXML_BC_APPEND(compiler, defers, defer, sxml_bytecode_defer, defer_descriptor,
                           &defer_index);
            status = queue_region(compiler,
                                  (pending_region){.patch_kind = SXML_REGION_PATCH_DEFER_BOUND,
                                                   .descriptor_index = defer_index,
                                                   .expression = let->bound_expression});
            if (status == SXML_STATUS_OK) {
                const uint8_t defer_flags =
                    (uint8_t)(let->has_single_reader ? SXML_BYTECODE_FLAG_SINGLE_READER : 0U);
                status = emit_instruction(
                    compiler,
                    (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_DEFER_BIND,
                                                .flags = defer_flags,
                                                .destination = (uint16_t)let->variable.value,
                                                .operand = defer_index},
                    NULL);
            }
            if (status == SXML_STATUS_OK) {
                status = push_action(compiler,
                                     (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                      .expression = let->body,
                                                      .destination = destination,
                                                      .flags = flags});
            }
            return status;
        }
        if (let->returns_bound_value) {
            return push_action(compiler, (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                          .expression = let->bound_expression,
                                                          .destination = destination,
                                                          .flags = flags});
        }
        if (let->variable.value == 0 || let->variable.value > UINT16_MAX) {
            return SXML_STATUS_LIMIT_EXCEEDED;
        }
        const bool inherits_content =
            let->is_content && (destination == 0 || (flags & SXML_BYTECODE_FLAG_CONTENT) != 0);
        const uint8_t bound_flags = (uint8_t)(inherits_content ? SXML_BYTECODE_FLAG_CONTENT : 0U);
        /* Push body first, then bound_expression (LIFO stack -> bound runs first). */
        status = push_action(compiler, (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                        .expression = let->body,
                                                        .destination = destination,
                                                        .flags = flags});
        if (status == SXML_STATUS_OK) {
            status = push_action(compiler, (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                            .expression = let->bound_expression,
                                                            .destination =
                                                                (uint16_t)let->variable.value,
                                                            .flags = bound_flags});
        }
        return status;
    }

    case SXML_IR_EXPRESSION_KIND_CONDITIONAL: {
        const sxml_ir_conditional *conditional = &expression->conditional;
        uint32_t patch_index = 0;
        compile_action_kind branch_patch_kind = SXML_COMPILE_ACTION_PATCH_BRANCH_ATOM;
        if (conditional->condition.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
            conditional->condition.slot.value <= UINT16_MAX) {
            status = emit_instruction(
                compiler,
                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_JUMP_IF_FALSE_SLOT,
                                            .flags = 0,
                                            .destination = (uint16_t)conditional->condition.slot.value,
                                            .operand = 0},
                &patch_index);
            branch_patch_kind = SXML_COMPILE_ACTION_PATCH_BRANCH_SLOT;
        } else {
            const sxml_bytecode_branch branch = {.condition = conditional->condition, .else_pc = 0};
            SXML_BC_APPEND(compiler, branches, branch, sxml_bytecode_branch, branch,
                           &patch_index);
            status = emit_instruction(
                compiler,
                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_JUMP_IF_FALSE_ATOM,
                                            .flags = 0,
                                            .destination = 0,
                                            .operand = patch_index},
                NULL);
            branch_patch_kind = SXML_COMPILE_ACTION_PATCH_BRANCH_ATOM;
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (destination == 0) {
            /* Tail conditional: both branches return/deliver directly. */
            status = push_action(compiler, (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                            .expression = conditional->else_branch,
                                                            .destination = 0,
                                                            .flags = flags});
            if (status == SXML_STATUS_OK) {
                status = push_action(
                    compiler,
                    (compile_action){.kind = branch_patch_kind, .patch_index = patch_index});
            }
            if (status == SXML_STATUS_OK) {
                status = push_action(compiler,
                                     (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                      .expression = conditional->then_branch,
                                                      .destination = 0,
                                                      .flags = flags});
            }
            return status;
        }
        /* Non-tail conditional: then jumps over else to join PC. */
        uint32_t join_slot = 0;
        status = allocate_join_slot(compiler, &join_slot);
        if (status == SXML_STATUS_OK) {
            status = push_action(
                compiler,
                (compile_action){.kind = SXML_COMPILE_ACTION_PATCH_JOIN_JUMP, .patch_index = join_slot});
        }
        if (status == SXML_STATUS_OK) {
            status = push_action(compiler, (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                            .expression = conditional->else_branch,
                                                            .destination = destination,
                                                            .flags = flags});
        }
        if (status == SXML_STATUS_OK) {
            status = push_action(
                compiler, (compile_action){.kind = branch_patch_kind, .patch_index = patch_index});
        }
        if (status == SXML_STATUS_OK) {
            status = push_action(
                compiler,
                (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_JOIN_JUMP, .patch_index = join_slot});
        }
        if (status == SXML_STATUS_OK) {
            status = push_action(compiler, (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                            .expression = conditional->then_branch,
                                                            .destination = destination,
                                                            .flags = flags});
        }
        return status;
    }

    case SXML_IR_EXPRESSION_KIND_GLOBAL_READ: {
        status = emit_instruction(
            compiler,
            (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_GLOBAL_READ,
                                        .flags = 0,
                                        .destination = 0,
                                        .operand = expression->global_read.global.value},
            NULL);
        if (status == SXML_STATUS_OK) {
            status = push_action(compiler,
                                 (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                  .expression = expression->global_read.body,
                                                  .destination = destination,
                                                  .flags = flags});
        }
        return status;
    }

    case SXML_IR_EXPRESSION_KIND_ATOM: {
        uint32_t packed = 0;
        if (!sxml_bytecode_pack_atom(expression->atom, &packed)) {
            return SXML_STATUS_LIMIT_EXCEEDED;
        }
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_LOAD_ATOM,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = packed},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_UNARY: {
        uint32_t packed = 0;
        if (!sxml_bytecode_pack_atom(expression->unary.operand, &packed)) {
            return SXML_STATUS_LIMIT_EXCEEDED;
        }
        const uint8_t unary_flags =
            (uint8_t)(flags | (expression->unary.operator == SXML_IR_UNARY_OPERATOR_MINUS
                                   ? SXML_BYTECODE_FLAG_UNARY_MINUS
                                   : 0U));
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_UNARY,
                                                            .flags = unary_flags,
                                                            .destination = destination,
                                                            .operand = packed},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_DOCUMENT_ORDER: {
        uint32_t packed = 0;
        if (!sxml_bytecode_pack_atom(expression->document_order.input, &packed)) {
            return SXML_STATUS_LIMIT_EXCEEDED;
        }
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_DOCUMENT_ORDER,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = packed},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_FUNCTION_DEFINITION:
        return emit_instruction(
            compiler,
            (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_FUNCTION_DEFINITION,
                                        .flags = flags,
                                        .destination = destination,
                                        .operand = expression->function_definition.function.value},
            NULL);

    case SXML_IR_EXPRESSION_KIND_SEQUENCE: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, atom_lists, atom_list, sxml_ir_atom_list,
                       expression->sequence, &descriptor_index);
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_SEQUENCE,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = descriptor_index},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_BINARY: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, binaries, binary, sxml_ir_binary, expression->binary,
                       &descriptor_index);
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_BINARY,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = descriptor_index},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_LOOKUP: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, lookups, lookup, sxml_ir_lookup, expression->lookup,
                       &descriptor_index);
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_LOOKUP,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = descriptor_index},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_STEP: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, steps, step, sxml_ir_step, expression->step,
                       &descriptor_index);
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_STEP,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = descriptor_index},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_CAST:
    case SXML_IR_EXPRESSION_KIND_CASTABLE: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, casts, cast, sxml_ir_cast, expression->cast,
                       &descriptor_index);
        const uint8_t opcode = expression->expression_kind == SXML_IR_EXPRESSION_KIND_CAST
                                   ? SXML_BYTECODE_CAST
                                   : SXML_BYTECODE_CASTABLE;
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = opcode,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = descriptor_index},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_INSTANCE_OF:
    case SXML_IR_EXPRESSION_KIND_TREAT: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, type_tests, type_test, sxml_ir_type_test,
                       expression->type_test, &descriptor_index);
        const uint8_t opcode = expression->expression_kind == SXML_IR_EXPRESSION_KIND_INSTANCE_OF
                                   ? SXML_BYTECODE_INSTANCE_OF
                                   : SXML_BYTECODE_TREAT;
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = opcode,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = descriptor_index},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_COERCE: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, coercions, coercion, sxml_ir_coercion,
                       expression->coercion, &descriptor_index);
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_COERCE,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = descriptor_index},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_MAP_CONSTRUCTOR: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, map_constructors, map_constructor,
                       sxml_ir_map_entry_list, expression->map_constructor.entries,
                       &descriptor_index);
        return emit_instruction(
            compiler,
            (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_MAP_CONSTRUCTOR,
                                        .flags = flags,
                                        .destination = destination,
                                        .operand = descriptor_index},
            NULL);
    }

    case SXML_IR_EXPRESSION_KIND_ARRAY_CONSTRUCTOR: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, array_constructors, array_constructor,
                       sxml_ir_array_constructor, expression->array_constructor, &descriptor_index);
        return emit_instruction(
            compiler,
            (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_ARRAY_CONSTRUCTOR,
                                        .flags = flags,
                                        .destination = destination,
                                        .operand = descriptor_index},
            NULL);
    }

    case SXML_IR_EXPRESSION_KIND_FUNCTION_REFERENCE: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, function_references, function_reference,
                       sxml_ir_function_reference, expression->function_reference,
                       &descriptor_index);
        return emit_instruction(
            compiler,
            (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_FUNCTION_REFERENCE,
                                        .flags = flags,
                                        .destination = destination,
                                        .operand = descriptor_index},
            NULL);
    }

    case SXML_IR_EXPRESSION_KIND_RAISE: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, raises, raise, sxml_ir_raise, expression->raise,
                       &descriptor_index);
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_RAISE,
                                                            .flags = 0,
                                                            .destination = 0,
                                                            .operand = descriptor_index},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_STATIC_CALL: {
        uint32_t descriptor_index = 0;
        const sxml_bytecode_static_call call_descriptor = {
            .call = expression->static_call,
            .item_demand = expression->item_demand,
            .deferred_input = expression->deferred_input};
        SXML_BC_APPEND(compiler, static_calls, static_call, sxml_bytecode_static_call,
                       call_descriptor, &descriptor_index);
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_STATIC_CALL,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = descriptor_index},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_DYNAMIC_CALL: {
        uint32_t descriptor_index = 0;
        const sxml_bytecode_dynamic_call call_descriptor = {.call = expression->dynamic_call,
                                                            .item_demand = expression->item_demand};
        SXML_BC_APPEND(compiler, dynamic_calls, dynamic_call, sxml_bytecode_dynamic_call,
                       call_descriptor, &descriptor_index);
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_DYNAMIC_CALL,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = descriptor_index},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_MAP: {
        const sxml_ir_map *map = &expression->map;
        const sxml_ir_expression *body_expr = sxml_ir_unit_get_expression(unit, map->body);
        const bool is_direct_step =
            body_expr->expression_kind == SXML_IR_EXPRESSION_KIND_STEP &&
            map->focus.context_position.value == 0 && map->focus.context_size.value == 0 &&
            body_expr->step.origin.atom_kind == SXML_IR_ATOM_KIND_SLOT &&
            body_expr->step.origin.slot.value == map->focus.context_value.value;
        uint32_t descriptor_index = 0;
        const sxml_bytecode_map map_descriptor = {.input = map->input,
                                                  .focus = map->focus,
                                                  .body_pc = 0,
                                                  .body_end_pc = 0,
                                                  .flags = map->flags,
                                                  .item_demand = expression->item_demand,
                                                  .is_navigational =
                                                      ir_map_body_is_navigational(unit, map),
                                                  .has_direct_step = is_direct_step,
                                                  .direct_step = is_direct_step
                                                                     ? body_expr->step
                                                                     : (sxml_ir_step){0},
                                                  .direct_step_item_demand =
                                                      is_direct_step ? body_expr->item_demand : 0U,
                                                  .source_body = map->body};
        SXML_BC_APPEND(compiler, maps, map, sxml_bytecode_map, map_descriptor,
                       &descriptor_index);
        status = queue_region(compiler, (pending_region){.patch_kind = SXML_REGION_PATCH_MAP_BODY,
                                                         .descriptor_index = descriptor_index,
                                                         .expression = map->body});
        if (status == SXML_STATUS_OK) {
            status = emit_instruction(compiler,
                                      (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_MAP,
                                                                  .flags = flags,
                                                                  .destination = destination,
                                                                  .operand = descriptor_index},
                                      NULL);
        }
        return status;
    }

    case SXML_IR_EXPRESSION_KIND_FILTER: {
        const sxml_ir_filter *filter = &expression->filter;
        uint32_t descriptor_index = 0;
        const sxml_bytecode_filter filter_descriptor = {
            .input = filter->input,
            .focus = filter->focus,
            .predicate_pc = 0,
            .index_key_pc = 0,
            .index_probe_pc = 0,
            .index_key_operator = filter->index.key_operator,
            .item_demand = expression->item_demand,
            .deferred_input = expression->deferred_input,
            .has_nonempty_deferred_input = expression->has_nonempty_deferred_input,
            .evaluates_once_with_size = filter->evaluates_once_with_size,
            .source_predicate = filter->predicate};
        SXML_BC_APPEND(compiler, filters, filter, sxml_bytecode_filter, filter_descriptor,
                       &descriptor_index);
        status = queue_region(compiler,
                              (pending_region){.patch_kind = SXML_REGION_PATCH_FILTER_PREDICATE,
                                               .descriptor_index = descriptor_index,
                                               .expression = filter->predicate});
        if (status == SXML_STATUS_OK && filter->index.key.value != 0) {
            status = queue_region(compiler,
                                  (pending_region){.patch_kind = SXML_REGION_PATCH_FILTER_INDEX_KEY,
                                                   .descriptor_index = descriptor_index,
                                                   .expression = filter->index.key});
        }
        if (status == SXML_STATUS_OK && filter->index.probe.value != 0) {
            status = queue_region(compiler,
                                  (pending_region){.patch_kind = SXML_REGION_PATCH_FILTER_INDEX_PROBE,
                                                   .descriptor_index = descriptor_index,
                                                   .expression = filter->index.probe});
        }
        if (status == SXML_STATUS_OK) {
            status = emit_instruction(compiler,
                                      (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_FILTER,
                                                                  .flags = flags,
                                                                  .destination = destination,
                                                                  .operand = descriptor_index},
                                      NULL);
        }
        return status;
    }

    case SXML_IR_EXPRESSION_KIND_QUANTIFIED: {
        const sxml_ir_quantified *quantified = &expression->quantified;
        uint32_t descriptor_index = 0;
        const sxml_bytecode_quantified descriptor = {.quantifier = quantified->quantifier,
                                                     .input = quantified->input,
                                                     .variable = quantified->variable,
                                                     .condition_pc = 0,
                                                     .source_condition = quantified->condition};
        SXML_BC_APPEND(compiler, quantifieds, quantified, sxml_bytecode_quantified,
                       descriptor, &descriptor_index);
        status = queue_region(compiler,
                              (pending_region){.patch_kind = SXML_REGION_PATCH_QUANTIFIED_CONDITION,
                                               .descriptor_index = descriptor_index,
                                               .expression = quantified->condition});
        if (status == SXML_STATUS_OK) {
            status = emit_instruction(compiler,
                                      (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_QUANTIFIED,
                                                                  .flags = flags,
                                                                  .destination = destination,
                                                                  .operand = descriptor_index},
                                      NULL);
        }
        return status;
    }

    case SXML_IR_EXPRESSION_KIND_SORT: {
        const sxml_ir_sort *sort = &expression->sort;
        const sxml_ir_sort_key_view keys = sxml_ir_unit_get_sort_keys(unit, sort->keys);
        const uint32_t first_key_index = compiler->program->sort_key_count;
        for (size_t key_index = 0; key_index < keys.sort_key_count; key_index += 1U) {
            const sxml_ir_sort_key source_key = keys.sort_keys[key_index];
            uint32_t appended_index = 0;
            const sxml_bytecode_sort_key key_descriptor = {.key_pc = 0,
                                                           .direction = source_key.direction,
                                                           .empty_order = source_key.empty_order,
                                                           .is_composite = source_key.is_composite,
                                                           .collation = source_key.collation,
                                                           .order = source_key.order,
                                                           .source_key = source_key.key};
            SXML_BC_APPEND(compiler, sort_keys, sort_key, sxml_bytecode_sort_key,
                           key_descriptor, &appended_index);
            status = queue_region(compiler, (pending_region){.patch_kind = SXML_REGION_PATCH_SORT_KEY,
                                                             .descriptor_index = appended_index,
                                                             .expression = source_key.key});
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        uint32_t descriptor_index = 0;
        const sxml_bytecode_sort descriptor = {.input = sort->input,
                                               .focus = sort->focus,
                                               .first_sort_key_index = first_key_index,
                                               .sort_key_count = (uint32_t)keys.sort_key_count};
        SXML_BC_APPEND(compiler, sorts, sort, sxml_bytecode_sort, descriptor,
                       &descriptor_index);
        return emit_instruction(compiler,
                                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_SORT,
                                                            .flags = flags,
                                                            .destination = destination,
                                                            .operand = descriptor_index},
                                NULL);
    }

    case SXML_IR_EXPRESSION_KIND_TRY_CATCH: {
        const sxml_ir_try_catch *try_catch = &expression->try_catch;
        const sxml_ir_catch_clause_view clauses =
            sxml_ir_unit_get_catch_clauses(unit, try_catch->catch_clauses);
        const uint32_t first_clause = compiler->program->catch_clause_count;
        for (size_t clause_index = 0; clause_index < clauses.catch_clause_count;
             clause_index += 1U) {
            const sxml_ir_catch_clause source_clause = clauses.catch_clauses[clause_index];
            uint32_t appended_index = 0;
            const sxml_bytecode_catch_clause clause = {.error_tests = source_clause.error_tests,
                                                       .error_details = source_clause.error_details,
                                                       .handler_pc = 0};
            SXML_BC_APPEND(compiler, catch_clauses, catch_clause,
                           sxml_bytecode_catch_clause, clause, &appended_index);
            status = queue_region(compiler,
                                  (pending_region){.patch_kind = SXML_REGION_PATCH_CATCH_HANDLER,
                                                   .descriptor_index = appended_index,
                                                   .expression = source_clause.handler});
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        uint32_t descriptor_index = 0;
        const sxml_bytecode_try_catch descriptor = {
            .body_pc = 0,
            .first_catch_clause_index = first_clause,
            .catch_clause_count = (uint32_t)clauses.catch_clause_count,
            .finally_pc = 0};
        SXML_BC_APPEND(compiler, try_catches, try_catch, sxml_bytecode_try_catch,
                       descriptor, &descriptor_index);
        status = queue_region(compiler, (pending_region){.patch_kind = SXML_REGION_PATCH_TRY_BODY,
                                                         .descriptor_index = descriptor_index,
                                                         .expression = try_catch->body});
        if (status == SXML_STATUS_OK && try_catch->finally_body.value != 0) {
            status = queue_region(compiler,
                                  (pending_region){.patch_kind = SXML_REGION_PATCH_TRY_FINALLY,
                                                   .descriptor_index = descriptor_index,
                                                   .expression = try_catch->finally_body});
        }
        if (status == SXML_STATUS_OK) {
            status = emit_instruction(compiler,
                                      (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_TRY_CATCH,
                                                                  .flags = flags,
                                                                  .destination = destination,
                                                                  .operand = descriptor_index},
                                      NULL);
        }
        return status;
    }

    case SXML_IR_EXPRESSION_KIND_DOCUMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_ELEMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_ATTRIBUTE_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_NAMESPACE_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_TEXT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_COMMENT_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_PROCESSING_INSTRUCTION_CONSTRUCTOR:
    case SXML_IR_EXPRESSION_KIND_SHALLOW_COPY: {
        const sxml_ir_node_construction *node = &expression->node_construction;
        bool content_is_sequence = false;
        sxml_ir_atom_list content_atoms = {0};
        if (node->content.value != 0) {
            const sxml_ir_expression *content_expr =
                sxml_ir_unit_get_expression(unit, node->content);
            if (content_expr->expression_kind == SXML_IR_EXPRESSION_KIND_SEQUENCE) {
                content_is_sequence = true;
                content_atoms = content_expr->sequence;
            }
        }
        uint32_t descriptor_index = 0;
        const sxml_bytecode_node descriptor = {.node_kind = expression->expression_kind,
                                               .node_construction = *node,
                                               .content_pc = 0,
                                               .content_is_sequence = content_is_sequence,
                                               .content_atoms = content_atoms};
        SXML_BC_APPEND(compiler, nodes, node, sxml_bytecode_node, descriptor,
                       &descriptor_index);
        if (node->content.value != 0) {
            status = queue_region(compiler, (pending_region){.patch_kind = SXML_REGION_PATCH_NODE_CONTENT,
                                                             .descriptor_index = descriptor_index,
                                                             .expression = node->content});
        }
        if (status == SXML_STATUS_OK) {
            status = emit_instruction(
                compiler,
                (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_CONSTRUCT_NODE,
                                            .flags = flags,
                                            .destination = destination,
                                            .operand = descriptor_index},
                NULL);
        }
        return status;
    }

    case SXML_IR_EXPRESSION_KIND_APPLY_TEMPLATES: {
        uint32_t descriptor_index = 0;
        SXML_BC_APPEND(compiler, apply_templates, apply_template, sxml_ir_apply_templates,
                       expression->apply_templates, &descriptor_index);
        return emit_instruction(
            compiler,
            (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_APPLY_TEMPLATES,
                                        .flags = flags,
                                        .destination = destination,
                                        .operand = descriptor_index},
            NULL);
    }

    case SXML_IR_EXPRESSION_KIND_STREAM: {
        uint32_t stream_index = 0;
        status = compile_stream_chain(compiler, expr_index, &stream_index);
        if (status == SXML_STATUS_OK) {
            status = emit_instruction(compiler,
                                      (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_STREAM,
                                                                  .flags = flags,
                                                                  .destination = destination,
                                                                  .operand = stream_index},
                                      NULL);
        }
        return status;
    }

    case SXML_IR_EXPRESSION_KIND_MERGE: {
        const sxml_ir_merge *merge = &expression->merge;
        const sxml_ir_merge_stream_view merge_streams =
            sxml_ir_unit_get_merge_streams(unit, merge->streams);
        const uint32_t first_merge_stream = compiler->program->merge_stream_count;
        for (size_t stream_offset = 0; stream_offset < merge_streams.merge_stream_count;
             stream_offset += 1U) {
            const sxml_ir_merge_stream source_stream = merge_streams.merge_streams[stream_offset];
            uint32_t stream_index = 0;
            status = compile_stream_chain(compiler, source_stream.stream, &stream_index);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            uint32_t ignored = 0;
            const sxml_bytecode_merge_stream entry = {.anchors = source_stream.anchors,
                                                      .stream_index = stream_index};
            SXML_BC_APPEND(compiler, merge_streams, merge_stream,
                           sxml_bytecode_merge_stream, entry, &ignored);
        }
        uint32_t descriptor_index = 0;
        const sxml_bytecode_merge descriptor = {
            .tuples = merge->tuples,
            .first_merge_stream_index = first_merge_stream,
            .merge_stream_count = (uint32_t)merge_streams.merge_stream_count,
            .heads = merge->heads,
            .order_pc = 0,
            .focus = merge->focus,
            .body_pc = 0};
        SXML_BC_APPEND(compiler, merges, merge, sxml_bytecode_merge, descriptor,
                       &descriptor_index);
        status = queue_region(compiler, (pending_region){.patch_kind = SXML_REGION_PATCH_MERGE_ORDER,
                                                         .descriptor_index = descriptor_index,
                                                         .expression = merge->order});
        if (status == SXML_STATUS_OK) {
            status = queue_region(compiler, (pending_region){.patch_kind = SXML_REGION_PATCH_MERGE_BODY,
                                                             .descriptor_index = descriptor_index,
                                                             .expression = merge->body});
        }
        if (status == SXML_STATUS_OK) {
            status = emit_instruction(compiler,
                                      (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_MERGE,
                                                                  .flags = flags,
                                                                  .destination = destination,
                                                                  .operand = descriptor_index},
                                      NULL);
        }
        return status;
    }
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static sxml_status drain_actions(bytecode_compiler *compiler) {
    sxml_status status = SXML_STATUS_OK;
    while (status == SXML_STATUS_OK && compiler->action_count > 0) {
        compiler->action_count -= 1U;
        const compile_action action = compiler->actions[compiler->action_count];
        switch (action.kind) {
        case SXML_COMPILE_ACTION_EMIT_EXPRESSION:
            status = emit_expression_action(compiler, action);
            break;
        case SXML_COMPILE_ACTION_PATCH_BRANCH_SLOT:
            compiler->program->instructions[action.patch_index].operand =
                compiler->program->instruction_count;
            break;
        case SXML_COMPILE_ACTION_PATCH_BRANCH_ATOM:
            compiler->program->branches[action.patch_index].else_pc =
                compiler->program->instruction_count;
            break;
        case SXML_COMPILE_ACTION_EMIT_JOIN_JUMP: {
            uint32_t jump_pc = 0;
            status = emit_instruction(compiler,
                                      (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_JUMP,
                                                                  .flags = 0,
                                                                  .destination = 0,
                                                                  .operand = 0},
                                      &jump_pc);
            if (status == SXML_STATUS_OK) {
                compiler->join_jump_pcs[action.patch_index] = jump_pc;
            }
            break;
        }
        case SXML_COMPILE_ACTION_PATCH_JOIN_JUMP: {
            const uint32_t jump_pc = compiler->join_jump_pcs[action.patch_index];
            compiler->program->instructions[jump_pc].operand =
                compiler->program->instruction_count;
            break;
        }
        case SXML_COMPILE_ACTION_PATCH_PLAN_SKIP:
            compiler->program->plan_hooks[action.patch_index].skip_pc =
                compiler->program->instruction_count;
            break;
        }
    }
    return status;
}

static void apply_region_pc(sxml_bytecode_program *program, pending_region region,
                            uint32_t entry_pc) {
    switch (region.patch_kind) {
    case SXML_REGION_PATCH_MAP_BODY:
        program->maps[region.descriptor_index].body_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_FILTER_PREDICATE:
        program->filters[region.descriptor_index].predicate_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_FILTER_INDEX_KEY:
        program->filters[region.descriptor_index].index_key_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_FILTER_INDEX_PROBE:
        program->filters[region.descriptor_index].index_probe_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_QUANTIFIED_CONDITION:
        program->quantifieds[region.descriptor_index].condition_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_SORT_KEY:
        program->sort_keys[region.descriptor_index].key_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_TRY_BODY:
        program->try_catches[region.descriptor_index].body_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_TRY_FINALLY:
        program->try_catches[region.descriptor_index].finally_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_CATCH_HANDLER:
        program->catch_clauses[region.descriptor_index].handler_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_NODE_CONTENT:
        program->nodes[region.descriptor_index].content_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_STREAM_PREDICATE:
        program->streams[region.descriptor_index].predicate_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_STREAM_BODY:
        program->streams[region.descriptor_index].body_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_MERGE_ORDER:
        program->merges[region.descriptor_index].order_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_MERGE_BODY:
        program->merges[region.descriptor_index].body_pc = entry_pc;
        break;
    case SXML_REGION_PATCH_DEFER_BOUND:
        program->defers[region.descriptor_index].bound_pc = entry_pc;
        break;
    }
}

static sxml_status resolve_pending_switches(bytecode_compiler *compiler, uint32_t start_patch) {
    sxml_status status = SXML_STATUS_OK;
    for (uint32_t patch_index = start_patch;
         status == SXML_STATUS_OK && patch_index < compiler->switch_patch_count;
         patch_index += 1U) {
        const pending_switch_patch patch = compiler->switch_patches[patch_index];
        uint32_t target_pc = 0;
        if (patch.target_expression.value < compiler->unit->expression_count &&
            compiler->expression_stamps[patch.target_expression.value] ==
                compiler->current_stamp) {
            target_pc = compiler->expression_pcs[patch.target_expression.value];
        } else {
            target_pc = compiler->program->instruction_count;
            status = push_action(compiler,
                                 (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                  .expression = patch.target_expression,
                                                  .destination = 0,
                                                  .flags = 0});
            if (status == SXML_STATUS_OK) {
                status = drain_actions(compiler);
            }
        }
        if (status == SXML_STATUS_OK) {
            switch (patch.kind) {
            case SXML_PC_PATCH_SWITCH_DEFAULT:
                compiler->program->switches[patch.descriptor_index].default_pc = target_pc;
                break;
            case SXML_PC_PATCH_SWITCH_CASE: {
                const sxml_bytecode_switch *switch_entry =
                    &compiler->program->switches[patch.descriptor_index];
                compiler->program->switch_cases[switch_entry->first_case_index + patch.case_offset]
                    .target_pc = target_pc;
                break;
            }
            case SXML_PC_PATCH_PLAN_FORWARD_CONTINUATION:
                compiler->program->plan_hooks[patch.descriptor_index].forward_continuation_pc =
                    target_pc;
                break;
            case SXML_PC_PATCH_PLAN_REGISTER_CONTINUATION:
                compiler->program->plan_hooks[patch.descriptor_index].register_continuation_pc =
                    target_pc;
                break;
            }
        }
    }
    return status;
}

static sxml_status compile_function(bytecode_compiler *compiler, uint32_t function_index) {
    const sxml_ir_function *function = &compiler->unit->functions[function_index];
    if (function->slot_count > UINT16_MAX) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    if (function->body.value == 0) {
        compiler->program->functions[function_index] =
            (sxml_bytecode_function){.entry_pc = 0, .first_pc = 0, .instruction_count = 0};
        return SXML_STATUS_OK;
    }

    compiler->current_stamp += 1U;
    compiler->current_function_module =
        function->module_number < compiler->unit->module_count ? function->module_number : 0U;
    compiler->region_count = 0;
    compiler->switch_patch_count = 0;
    compiler->join_jump_count = 0;

    const uint32_t first_pc = compiler->program->instruction_count;
    sxml_status status = push_action(compiler,
                                     (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                      .expression = function->body,
                                                      .destination = 0,
                                                      .flags = 0});
    if (status == SXML_STATUS_OK) {
        status = drain_actions(compiler);
    }
    if (status == SXML_STATUS_OK) {
        status = resolve_pending_switches(compiler, 0U);
    }

    /* Drain all sub-expression regions queued while compiling this function
       (breadth-first; regions may queue nested regions or switches). */
    for (uint32_t region_index = 0;
         status == SXML_STATUS_OK && region_index < compiler->region_count; region_index += 1U) {
        const pending_region region = compiler->regions[region_index];
        const uint32_t region_entry_pc = compiler->program->instruction_count;
        const uint32_t patch_start = compiler->switch_patch_count;
        apply_region_pc(compiler->program, region, region_entry_pc);
        compiler->current_stamp += 1U;
        status = push_action(compiler, (compile_action){.kind = SXML_COMPILE_ACTION_EMIT_EXPRESSION,
                                                        .expression = region.expression,
                                                        .destination = 0,
                                                        .flags = 0});
        if (status == SXML_STATUS_OK) {
            status = drain_actions(compiler);
        }
        if (status == SXML_STATUS_OK && patch_start < compiler->switch_patch_count) {
            status = resolve_pending_switches(compiler, patch_start);
        }
        if (status == SXML_STATUS_OK && region.patch_kind == SXML_REGION_PATCH_MAP_BODY) {
            compiler->program->maps[region.descriptor_index].body_end_pc =
                compiler->program->instruction_count;
        }
    }

    if (status == SXML_STATUS_OK) {
        compiler->program->functions[function_index] = (sxml_bytecode_function){
            .entry_pc = first_pc,
            .first_pc = first_pc,
            .instruction_count = compiler->program->instruction_count - first_pc};
    }
    return status;
}

/* ----------------------------------------------------- Public lifecycle */

void sxml_bytecode_program_destroy(sxml_bytecode_program *program) {
    if (program == NULL) {
        return;
    }
    const sxml_allocator allocator = program->allocator;
    sxml_allocator_release(allocator, program->instructions);
    sxml_allocator_release(allocator, program->functions);
    sxml_allocator_release(allocator, program->spans);
    sxml_allocator_release(allocator, program->branches);
    sxml_allocator_release(allocator, program->switches);
    sxml_allocator_release(allocator, program->switch_cases);
    sxml_allocator_release(allocator, program->atom_lists);
    sxml_allocator_release(allocator, program->binaries);
    sxml_allocator_release(allocator, program->lookups);
    sxml_allocator_release(allocator, program->steps);
    sxml_allocator_release(allocator, program->casts);
    sxml_allocator_release(allocator, program->type_tests);
    sxml_allocator_release(allocator, program->coercions);
    sxml_allocator_release(allocator, program->map_constructors);
    sxml_allocator_release(allocator, program->array_constructors);
    sxml_allocator_release(allocator, program->function_references);
    sxml_allocator_release(allocator, program->raises);
    sxml_allocator_release(allocator, program->static_calls);
    sxml_allocator_release(allocator, program->dynamic_calls);
    sxml_allocator_release(allocator, program->maps);
    sxml_allocator_release(allocator, program->filters);
    sxml_allocator_release(allocator, program->quantifieds);
    sxml_allocator_release(allocator, program->sorts);
    sxml_allocator_release(allocator, program->sort_keys);
    sxml_allocator_release(allocator, program->try_catches);
    sxml_allocator_release(allocator, program->catch_clauses);
    sxml_allocator_release(allocator, program->nodes);
    sxml_allocator_release(allocator, program->apply_templates);
    sxml_allocator_release(allocator, program->streams);
    sxml_allocator_release(allocator, program->merges);
    sxml_allocator_release(allocator, program->merge_streams);
    sxml_allocator_release(allocator, program->defers);
    sxml_allocator_release(allocator, program->plan_hooks);
    sxml_allocator_release(allocator, program);
}

sxml_bytecode_span_entry sxml_bytecode_lookup_span(const sxml_bytecode_program *program,
                                                   uint32_t instruction_number) {
    if (program == NULL || program->span_count == 0 || instruction_number == 0) {
        return (sxml_bytecode_span_entry){0};
    }
    uint32_t low = 0;
    uint32_t high = program->span_count;
    while (low < high) {
        const uint32_t middle = low + (high - low) / 2U;
        const uint32_t entry_pc = program->spans[middle].pc;
        if (entry_pc == instruction_number) {
            return program->spans[middle];
        }
        if (entry_pc < instruction_number) {
            low = middle + 1U;
        } else {
            high = middle;
        }
    }
    return (sxml_bytecode_span_entry){0};
}

sxml_status sxml_bytecode_compile(const sxml_ir_unit *unit, sxml_bytecode_program **program) {
    if (unit == NULL || program == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *program = NULL;
    const sxml_allocator allocator = unit->allocator;

    void *program_memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_bytecode_program),
                                  .alignment = alignof(sxml_bytecode_program)},
        &program_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_bytecode_program *built = (sxml_bytecode_program *)program_memory;
    memset(built, 0, sizeof(*built));
    built->allocator = allocator;

    bytecode_compiler compiler;
    memset(&compiler, 0, sizeof(compiler));
    compiler.unit = unit;
    compiler.allocator = allocator;
    compiler.program = built;

    /* Reserve instruction index 0 as NOP sentinel (SXML_BYTECODE_PC_NONE). */
    status = emit_instruction(&compiler, (sxml_bytecode_instruction){.opcode = SXML_BYTECODE_NOP},
                              NULL);

    /* Allocate 1-based function table. */
    if (status == SXML_STATUS_OK && unit->function_count > 0) {
        void *functions_memory = NULL;
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count =
                                          (size_t)unit->function_count * sizeof(sxml_bytecode_function),
                                      .alignment = alignof(sxml_bytecode_function)},
            &functions_memory);
        built->functions = (sxml_bytecode_function *)functions_memory;
        if (status == SXML_STATUS_OK) {
            memset(built->functions, 0,
                   (size_t)unit->function_count * sizeof(sxml_bytecode_function));
            built->function_count = unit->function_count;
        }
    }

    /* Allocate temporary expression->pc table for SWITCH_ELEMENT backpatching. */
    if (status == SXML_STATUS_OK && unit->expression_count > 0) {
        void *pcs_memory = NULL;
        void *stamps_memory = NULL;
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count =
                                          (size_t)unit->expression_count * sizeof(uint32_t),
                                      .alignment = alignof(uint32_t)},
            &pcs_memory);
        if (status == SXML_STATUS_OK) {
            status = sxml_allocator_allocate(
                allocator,
                (sxml_allocation_request){.byte_count =
                                              (size_t)unit->expression_count * sizeof(uint32_t),
                                          .alignment = alignof(uint32_t)},
                &stamps_memory);
        }
        compiler.expression_pcs = (uint32_t *)pcs_memory;
        compiler.expression_stamps = (uint32_t *)stamps_memory;
        if (status == SXML_STATUS_OK) {
            memset(compiler.expression_stamps, 0,
                   (size_t)unit->expression_count * sizeof(uint32_t));
        }
    }

    for (uint32_t function_index = 1U;
         status == SXML_STATUS_OK && function_index < unit->function_count; function_index += 1U) {
        status = compile_function(&compiler, function_index);
    }

    sxml_allocator_release(allocator, compiler.actions);
    sxml_allocator_release(allocator, compiler.join_jump_pcs);
    sxml_allocator_release(allocator, compiler.regions);
    sxml_allocator_release(allocator, compiler.switch_patches);
    sxml_allocator_release(allocator, compiler.expression_pcs);
    sxml_allocator_release(allocator, compiler.expression_stamps);

    if (status == SXML_STATUS_OK) {
        status = sxml_bytecode_verify(unit, built);
    }
    if (status != SXML_STATUS_OK) {
        sxml_bytecode_program_destroy(built);
        return status;
    }
    *program = built;
    return SXML_STATUS_OK;
}
