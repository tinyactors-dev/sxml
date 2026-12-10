#include "bytecode_internal.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Static verifier for linear register bytecode (docs/BYTECODE.md, Task 5).
 *
 * Runs at the end of sxml_bytecode_compile and after decoding a format-2
 * .sxmlc image, guaranteeing that the VM never sees an out-of-bounds PC,
 * slot, descriptor index, atom, native target, or malformed jump target.
 */

typedef struct verify_scope {
    const sxml_ir_unit *unit;
    const sxml_bytecode_program *program;
    uint32_t first_pc;
    uint32_t end_pc;
    uint32_t slot_count;
} verify_scope;

static bool pc_in_scope(const verify_scope *scope, uint32_t pc) {
    return pc >= scope->first_pc && pc < scope->end_pc;
}

static bool forward_pc_in_scope(const verify_scope *scope, uint32_t from_pc, uint32_t target_pc) {
    return target_pc > from_pc && target_pc < scope->end_pc;
}

static bool optional_pc_in_scope(const verify_scope *scope, uint32_t pc) {
    return pc == SXML_BYTECODE_PC_NONE || pc_in_scope(scope, pc);
}

static bool slot_in_scope(const verify_scope *scope, sxml_ir_slot slot) {
    return slot.value != 0 && slot.value <= scope->slot_count;
}

static bool optional_slot_in_scope(const verify_scope *scope, sxml_ir_slot slot) {
    return slot.value == 0 || slot.value <= scope->slot_count;
}

static bool atom_is_valid(const verify_scope *scope, sxml_ir_atom atom) {
    switch (atom.atom_kind) {
    case SXML_IR_ATOM_KIND_NONE:
        return true;
    case SXML_IR_ATOM_KIND_SLOT:
        return slot_in_scope(scope, atom.slot);
    case SXML_IR_ATOM_KIND_CONSTANT:
        return atom.constant.value != 0 && atom.constant.value < scope->unit->constant_count;
    case SXML_IR_ATOM_KIND_GLOBAL_VARIABLE:
        return atom.global_variable.value != 0 &&
               atom.global_variable.value < scope->unit->global_variable_count;
    }
    return false;
}

static bool required_atom_is_valid(const verify_scope *scope, sxml_ir_atom atom) {
    return atom.atom_kind != SXML_IR_ATOM_KIND_NONE && atom_is_valid(scope, atom);
}

static bool atom_list_is_valid(const verify_scope *scope, sxml_ir_atom_list list) {
    if (list.atom_count == 0) {
        return true;
    }
    if (list.first_atom_index >= scope->unit->atom_count ||
        list.atom_count > scope->unit->atom_count - list.first_atom_index) {
        return false;
    }
    for (uint32_t offset = 0; offset < list.atom_count; offset += 1U) {
        if (!required_atom_is_valid(scope, scope->unit->atoms[list.first_atom_index + offset])) {
            return false;
        }
    }
    return true;
}

static bool focus_is_valid(const verify_scope *scope, sxml_ir_focus focus) {
    return optional_slot_in_scope(scope, focus.context_value) &&
           optional_slot_in_scope(scope, focus.context_position) &&
           optional_slot_in_scope(scope, focus.context_size);
}

static bool function_target_is_valid(const sxml_ir_unit *unit, sxml_ir_function_target target) {
    switch (target.target_kind) {
    case SXML_IR_FUNCTION_TARGET_KIND_NONE:
        return false;
    case SXML_IR_FUNCTION_TARGET_KIND_IR_FUNCTION:
        return target.function.value != 0 && target.function.value < unit->function_count;
    case SXML_IR_FUNCTION_TARGET_KIND_NATIVE:
        return target.native_function != NULL;
    case SXML_IR_FUNCTION_TARGET_KIND_CONSTRUCTOR:
        return target.constructor_type.index != 0;
    }
    return false;
}

static bool verify_stream_chain(const verify_scope *scope, uint32_t root_stream_index) {
    if (root_stream_index == 0 || root_stream_index >= scope->program->stream_count) {
        return false;
    }
    uint32_t current = root_stream_index;
    for (uint32_t hops = 0; hops < scope->program->stream_count && current != 0; hops += 1U) {
        if (current >= scope->program->stream_count) {
            return false;
        }
        const sxml_bytecode_stream *entry = &scope->program->streams[current];
        if (!atom_is_valid(scope, entry->stream.origin) ||
            !focus_is_valid(scope, entry->stream.focus) ||
            !optional_slot_in_scope(scope, entry->stream.position_counter) ||
            !optional_slot_in_scope(scope, entry->stream.fold) ||
            !optional_pc_in_scope(scope, entry->predicate_pc) ||
            !optional_pc_in_scope(scope, entry->body_pc)) {
            return false;
        }
        if (entry->child_stream_index == 0) {
            return true;
        }
        if (entry->child_stream_index <= current) {
            /* Stream chains are strictly forward-linked (acyclic). */
            return false;
        }
        current = entry->child_stream_index;
    }
    return false;
}

static bool instruction_terminates_region(sxml_bytecode_instruction instruction) {
    switch ((sxml_bytecode_opcode)instruction.opcode) {
    case SXML_BYTECODE_JUMP:
    case SXML_BYTECODE_SWITCH_ELEMENT:
    case SXML_BYTECODE_RAISE:
        return true;
    case SXML_BYTECODE_NOP:
    case SXML_BYTECODE_JUMP_IF_FALSE_SLOT:
    case SXML_BYTECODE_JUMP_IF_FALSE_ATOM:
    case SXML_BYTECODE_GLOBAL_READ:
    case SXML_BYTECODE_DEFER_BIND:
    case SXML_BYTECODE_TRY_PLAN:
    case SXML_BYTECODE_OPCODE_COUNT:
        return false;
    case SXML_BYTECODE_LOAD_ATOM:
    case SXML_BYTECODE_SEQUENCE:
    case SXML_BYTECODE_UNARY:
    case SXML_BYTECODE_BINARY:
    case SXML_BYTECODE_LOOKUP:
    case SXML_BYTECODE_STEP:
    case SXML_BYTECODE_DOCUMENT_ORDER:
    case SXML_BYTECODE_CAST:
    case SXML_BYTECODE_CASTABLE:
    case SXML_BYTECODE_INSTANCE_OF:
    case SXML_BYTECODE_TREAT:
    case SXML_BYTECODE_COERCE:
    case SXML_BYTECODE_MAP_CONSTRUCTOR:
    case SXML_BYTECODE_ARRAY_CONSTRUCTOR:
    case SXML_BYTECODE_FUNCTION_DEFINITION:
    case SXML_BYTECODE_FUNCTION_REFERENCE:
    case SXML_BYTECODE_STATIC_CALL:
    case SXML_BYTECODE_DYNAMIC_CALL:
    case SXML_BYTECODE_MAP:
    case SXML_BYTECODE_FILTER:
    case SXML_BYTECODE_QUANTIFIED:
    case SXML_BYTECODE_SORT:
    case SXML_BYTECODE_TRY_CATCH:
    case SXML_BYTECODE_CONSTRUCT_NODE:
    case SXML_BYTECODE_APPLY_TEMPLATES:
    case SXML_BYTECODE_STREAM:
    case SXML_BYTECODE_MERGE:
        return instruction.destination == 0;
    }
    return false;
}

static bool verify_instruction(const verify_scope *scope, uint32_t pc,
                               sxml_bytecode_instruction instruction) {
    const sxml_bytecode_program *program = scope->program;
    const sxml_ir_unit *unit = scope->unit;
    if (instruction.opcode >= SXML_BYTECODE_OPCODE_COUNT) {
        return false;
    }
    if (instruction.destination > scope->slot_count) {
        return false;
    }
    const bool has_next_pc = pc + 1U < scope->end_pc;

    switch ((sxml_bytecode_opcode)instruction.opcode) {
    case SXML_BYTECODE_NOP:
    case SXML_BYTECODE_OPCODE_COUNT:
        return false;

    case SXML_BYTECODE_JUMP:
        return instruction.destination == 0 && forward_pc_in_scope(scope, pc, instruction.operand);

    case SXML_BYTECODE_JUMP_IF_FALSE_SLOT:
        return has_next_pc && instruction.destination != 0 &&
               forward_pc_in_scope(scope, pc, instruction.operand);

    case SXML_BYTECODE_JUMP_IF_FALSE_ATOM:
        if (!has_next_pc || instruction.destination != 0 ||
            instruction.operand >= program->branch_count) {
            return false;
        }
        return required_atom_is_valid(scope, program->branches[instruction.operand].condition) &&
               forward_pc_in_scope(scope, pc, program->branches[instruction.operand].else_pc);

    case SXML_BYTECODE_SWITCH_ELEMENT: {
        if (instruction.destination != 0 || instruction.operand >= program->switch_count) {
            return false;
        }
        const sxml_bytecode_switch *entry = &program->switches[instruction.operand];
        if (!required_atom_is_valid(scope, entry->input) ||
            !forward_pc_in_scope(scope, pc, entry->default_pc) ||
            entry->first_case_index > program->switch_case_count ||
            entry->case_count > program->switch_case_count - entry->first_case_index) {
            return false;
        }
        for (uint32_t offset = 0; offset < entry->case_count; offset += 1U) {
            if (!forward_pc_in_scope(
                    scope, pc, program->switch_cases[entry->first_case_index + offset].target_pc)) {
                return false;
            }
        }
        return true;
    }

    case SXML_BYTECODE_GLOBAL_READ:
        return has_next_pc && instruction.destination == 0 && instruction.operand != 0 &&
               instruction.operand < unit->global_variable_count;

    case SXML_BYTECODE_DEFER_BIND: {
        if (!has_next_pc || instruction.destination == 0 ||
            instruction.operand >= program->defer_count) {
            return false;
        }
        const sxml_bytecode_defer *entry = &program->defers[instruction.operand];
        return pc_in_scope(scope, entry->bound_pc);
    }

    case SXML_BYTECODE_TRY_PLAN: {
        if (!has_next_pc || instruction.operand >= program->plan_hook_count) {
            return false;
        }
        const sxml_bytecode_plan_hook *hook = &program->plan_hooks[instruction.operand];
        if (hook->skip_pc <= pc || hook->skip_pc > scope->end_pc) {
            return false;
        }
        if (hook->skip_pc == scope->end_pc && instruction.destination != 0) {
            return false;
        }
        return optional_pc_in_scope(scope, hook->forward_continuation_pc) &&
               optional_pc_in_scope(scope, hook->register_continuation_pc);
    }

    case SXML_BYTECODE_LOAD_ATOM: {
        if (instruction.destination != 0 && !has_next_pc) {
            return false;
        }
        const sxml_ir_atom atom = sxml_bytecode_unpack_atom(instruction.operand);
        return atom_is_valid(scope, atom);
    }

    case SXML_BYTECODE_UNARY:
    case SXML_BYTECODE_DOCUMENT_ORDER: {
        if (instruction.destination != 0 && !has_next_pc) {
            return false;
        }
        const sxml_ir_atom atom = sxml_bytecode_unpack_atom(instruction.operand);
        return required_atom_is_valid(scope, atom);
    }

    case SXML_BYTECODE_SEQUENCE:
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->atom_list_count) {
            return false;
        }
        return atom_list_is_valid(scope, program->atom_lists[instruction.operand]);

    case SXML_BYTECODE_BINARY: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->binary_count) {
            return false;
        }
        const sxml_ir_binary *binary = &program->binaries[instruction.operand];
        return required_atom_is_valid(scope, binary->left_operand) &&
               required_atom_is_valid(scope, binary->right_operand);
    }

    case SXML_BYTECODE_LOOKUP: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->lookup_count) {
            return false;
        }
        const sxml_ir_lookup *lookup = &program->lookups[instruction.operand];
        return required_atom_is_valid(scope, lookup->value) &&
               atom_is_valid(scope, lookup->key);
    }

    case SXML_BYTECODE_STEP: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->step_count) {
            return false;
        }
        const sxml_ir_step *step = &program->steps[instruction.operand];
        return required_atom_is_valid(scope, step->origin);
    }

    case SXML_BYTECODE_CAST:
    case SXML_BYTECODE_CASTABLE: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->cast_count) {
            return false;
        }
        return required_atom_is_valid(scope, program->casts[instruction.operand].value);
    }

    case SXML_BYTECODE_INSTANCE_OF:
    case SXML_BYTECODE_TREAT: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->type_test_count) {
            return false;
        }
        return required_atom_is_valid(scope, program->type_tests[instruction.operand].value);
    }

    case SXML_BYTECODE_COERCE: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->coercion_count) {
            return false;
        }
        return required_atom_is_valid(scope, program->coercions[instruction.operand].value);
    }

    case SXML_BYTECODE_MAP_CONSTRUCTOR: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->map_constructor_count) {
            return false;
        }
        const sxml_ir_map_entry_list entries = program->map_constructors[instruction.operand];
        if (entries.map_entry_count > 0 &&
            (entries.first_map_entry_index >= unit->map_entry_count ||
             entries.map_entry_count > unit->map_entry_count - entries.first_map_entry_index)) {
            return false;
        }
        for (uint32_t offset = 0; offset < entries.map_entry_count; offset += 1U) {
            const sxml_ir_map_entry entry = unit->map_entries[entries.first_map_entry_index + offset];
            if (!required_atom_is_valid(scope, entry.key) || !atom_is_valid(scope, entry.value)) {
                return false;
            }
        }
        return true;
    }

    case SXML_BYTECODE_ARRAY_CONSTRUCTOR: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->array_constructor_count) {
            return false;
        }
        return atom_list_is_valid(scope,
                                  program->array_constructors[instruction.operand].members);
    }

    case SXML_BYTECODE_FUNCTION_DEFINITION:
        return (instruction.destination == 0 || has_next_pc) && instruction.operand != 0 &&
               instruction.operand < unit->function_count;

    case SXML_BYTECODE_FUNCTION_REFERENCE: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->function_reference_count) {
            return false;
        }
        return function_target_is_valid(unit,
                                        program->function_references[instruction.operand].target);
    }

    case SXML_BYTECODE_RAISE:
        return instruction.destination == 0 && instruction.operand < program->raise_count;

    case SXML_BYTECODE_STATIC_CALL: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->static_call_count) {
            return false;
        }
        const sxml_bytecode_static_call *entry = &program->static_calls[instruction.operand];
        const sxml_ir_static_call *call = &entry->call;
        return optional_slot_in_scope(scope, entry->deferred_input) &&
               function_target_is_valid(unit, call->target) &&
               atom_list_is_valid(scope, call->arguments);
    }

    case SXML_BYTECODE_DYNAMIC_CALL: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->dynamic_call_count) {
            return false;
        }
        const sxml_ir_dynamic_call *call = &program->dynamic_calls[instruction.operand].call;
        return required_atom_is_valid(scope, call->function_item) &&
               atom_list_is_valid(scope, call->arguments);
    }

    case SXML_BYTECODE_MAP: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->map_count) {
            return false;
        }
        const sxml_bytecode_map *entry = &program->maps[instruction.operand];
        return required_atom_is_valid(scope, entry->input) &&
               focus_is_valid(scope, entry->focus) && pc_in_scope(scope, entry->body_pc) &&
               entry->body_end_pc > entry->body_pc && entry->body_end_pc <= scope->end_pc;
    }

    case SXML_BYTECODE_FILTER: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->filter_count) {
            return false;
        }
        const sxml_bytecode_filter *entry = &program->filters[instruction.operand];
        return required_atom_is_valid(scope, entry->input) &&
               focus_is_valid(scope, entry->focus) &&
               optional_slot_in_scope(scope, entry->deferred_input) &&
               pc_in_scope(scope, entry->predicate_pc) &&
               optional_pc_in_scope(scope, entry->index_key_pc) &&
               optional_pc_in_scope(scope, entry->index_probe_pc);
    }

    case SXML_BYTECODE_QUANTIFIED: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->quantified_count) {
            return false;
        }
        const sxml_bytecode_quantified *entry = &program->quantifieds[instruction.operand];
        return required_atom_is_valid(scope, entry->input) &&
               optional_slot_in_scope(scope, entry->variable) &&
               pc_in_scope(scope, entry->condition_pc);
    }

    case SXML_BYTECODE_SORT: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->sort_count) {
            return false;
        }
        const sxml_bytecode_sort *entry = &program->sorts[instruction.operand];
        if (!required_atom_is_valid(scope, entry->input) || !focus_is_valid(scope, entry->focus) ||
            entry->first_sort_key_index > program->sort_key_count ||
            entry->sort_key_count > program->sort_key_count - entry->first_sort_key_index) {
            return false;
        }
        for (uint32_t offset = 0; offset < entry->sort_key_count; offset += 1U) {
            const sxml_bytecode_sort_key *key =
                &program->sort_keys[entry->first_sort_key_index + offset];
            if (!pc_in_scope(scope, key->key_pc) || !atom_is_valid(scope, key->collation) ||
                !atom_is_valid(scope, key->order)) {
                return false;
            }
        }
        return true;
    }

    case SXML_BYTECODE_TRY_CATCH: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->try_catch_count) {
            return false;
        }
        const sxml_bytecode_try_catch *entry = &program->try_catches[instruction.operand];
        if (!pc_in_scope(scope, entry->body_pc) || !optional_pc_in_scope(scope, entry->finally_pc) ||
            entry->first_catch_clause_index > program->catch_clause_count ||
            entry->catch_clause_count >
                program->catch_clause_count - entry->first_catch_clause_index) {
            return false;
        }
        for (uint32_t offset = 0; offset < entry->catch_clause_count; offset += 1U) {
            const sxml_bytecode_catch_clause *clause =
                &program->catch_clauses[entry->first_catch_clause_index + offset];
            if (!optional_slot_in_scope(scope, clause->error_details) ||
                !pc_in_scope(scope, clause->handler_pc)) {
                return false;
            }
        }
        return true;
    }

    case SXML_BYTECODE_CONSTRUCT_NODE: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->node_count) {
            return false;
        }
        const sxml_bytecode_node *entry = &program->nodes[instruction.operand];
        if (!atom_is_valid(scope, entry->node_construction.name) ||
            !atom_is_valid(scope, entry->node_construction.value) ||
            !optional_pc_in_scope(scope, entry->content_pc)) {
            return false;
        }
        if (entry->content_is_sequence && !atom_list_is_valid(scope, entry->content_atoms)) {
            return false;
        }
        return true;
    }

    case SXML_BYTECODE_APPLY_TEMPLATES: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->apply_template_count) {
            return false;
        }
        const sxml_ir_apply_templates *apply = &program->apply_templates[instruction.operand];
        return atom_is_valid(scope, apply->select) && focus_is_valid(scope, apply->focus) &&
               atom_is_valid(scope, apply->parameters) &&
               atom_is_valid(scope, apply->tunnel_parameters) &&
               atom_is_valid(scope, apply->separator);
    }

    case SXML_BYTECODE_STREAM:
        if (instruction.destination != 0 && !has_next_pc) {
            return false;
        }
        return verify_stream_chain(scope, instruction.operand);

    case SXML_BYTECODE_MERGE: {
        if ((instruction.destination != 0 && !has_next_pc) ||
            instruction.operand >= program->merge_count) {
            return false;
        }
        const sxml_bytecode_merge *entry = &program->merges[instruction.operand];
        if (!atom_is_valid(scope, entry->tuples) ||
            !optional_slot_in_scope(scope, entry->heads) ||
            !focus_is_valid(scope, entry->focus) || !pc_in_scope(scope, entry->order_pc) ||
            !pc_in_scope(scope, entry->body_pc) ||
            entry->first_merge_stream_index > program->merge_stream_count ||
            entry->merge_stream_count >
                program->merge_stream_count - entry->first_merge_stream_index) {
            return false;
        }
        for (uint32_t offset = 0; offset < entry->merge_stream_count; offset += 1U) {
            const sxml_bytecode_merge_stream *merge_stream =
                &program->merge_streams[entry->first_merge_stream_index + offset];
            if (!atom_is_valid(scope, merge_stream->anchors) ||
                !verify_stream_chain(scope, merge_stream->stream_index)) {
                return false;
            }
        }
        return true;
    }
    }
    return false;
}

sxml_status sxml_bytecode_verify(const sxml_ir_unit *unit, const sxml_bytecode_program *program) {
    if (unit == NULL || program == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (program->instruction_count < 1U || program->instructions == NULL ||
        program->instructions[0].opcode != SXML_BYTECODE_NOP) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (program->function_count != unit->function_count) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (program->function_count > 0 && program->functions == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (program->stream_count > 0 && program->streams == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }

    for (uint32_t function_index = 1U; function_index < program->function_count;
         function_index += 1U) {
        const sxml_bytecode_function *bc_function = &program->functions[function_index];
        const sxml_ir_function *ir_function = &unit->functions[function_index];
        if (ir_function->slot_count > UINT16_MAX) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        if (bc_function->instruction_count == 0) {
            if (bc_function->entry_pc != 0 || bc_function->first_pc != 0) {
                return SXML_STATUS_INVALID_ARGUMENT;
            }
            continue;
        }
        if (bc_function->first_pc == 0 ||
            bc_function->first_pc >= program->instruction_count ||
            bc_function->instruction_count > program->instruction_count - bc_function->first_pc) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        const uint32_t end_pc = bc_function->first_pc + bc_function->instruction_count;
        if (bc_function->entry_pc < bc_function->first_pc || bc_function->entry_pc >= end_pc) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        const verify_scope scope = {.unit = unit,
                                    .program = program,
                                    .first_pc = bc_function->first_pc,
                                    .end_pc = end_pc,
                                    .slot_count = ir_function->slot_count};
        for (uint32_t pc = scope.first_pc; pc < scope.end_pc; pc += 1U) {
            if (!verify_instruction(&scope, pc, program->instructions[pc])) {
                return SXML_STATUS_INVALID_ARGUMENT;
            }
        }
        if (!instruction_terminates_region(program->instructions[end_pc - 1U])) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
    }

    for (uint32_t span_index = 0; span_index < program->span_count; span_index += 1U) {
        const sxml_bytecode_span_entry entry = program->spans[span_index];
        if (entry.pc == 0 || entry.pc >= program->instruction_count) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        if (unit->module_count > 0 && entry.module_number >= unit->module_count) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        if (span_index > 0 && program->spans[span_index - 1U].pc >= entry.pc) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
    }
    return SXML_STATUS_OK;
}
