#include "program_internal.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "bytecode_internal.h"

/*
 * Format-2 linear register bytecode codec for .sxmlc containers
 * (docs/BYTECODE.md, Task 5b).
 *
 * Encodes and decodes sxml_bytecode_program directly with zero
 * unit->expressions[] serialized or allocated on load. After relocation,
 * switch_cases are re-sorted by the target processor's expanded name
 * identifiers so binary search stays valid across processors.
 */

enum {
    SXML_PROGRAM_BYTECODE_MAX_ITEMS = 2000000U,
};

typedef struct table_allocation_request {
    sxml_allocator allocator;
    size_t element_size;
    size_t element_alignment;
    uint32_t element_count;
} table_allocation_request;

static sxml_status allocate_zeroed_table(const table_allocation_request *request, void **memory) {
    *memory = NULL;
    if (request->element_count == 0) {
        return SXML_STATUS_OK;
    }
    if (request->element_count > SXML_PROGRAM_BYTECODE_MAX_ITEMS ||
        (size_t)request->element_count > SIZE_MAX / request->element_size) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    const size_t byte_count = (size_t)request->element_count * request->element_size;
    const sxml_status status = sxml_allocator_allocate(
        request->allocator,
        (sxml_allocation_request){.byte_count = byte_count,
                                  .alignment = request->element_alignment},
        memory);
    if (status == SXML_STATUS_OK) {
        memset(*memory, 0, byte_count);
    }
    return status;
}

static sxml_status read_bounded_count(sxml_binary_reader *reader, uint32_t *count) {
    uint64_t wide = 0;
    const sxml_status status = sxml_binary_read_varuint(reader, &wide);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (wide > SXML_PROGRAM_BYTECODE_MAX_ITEMS) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    *count = (uint32_t)wide;
    return SXML_STATUS_OK;
}

/* ----------------------------------------------------- Shared step codec */

static sxml_status encode_step(sxml_program_encoder *encoder, const sxml_ir_step *step) {
    uint32_t node_test_id = 0;
    const uint8_t flags = (uint8_t)((step->has_qualified_name_test ? 1U : 0U) |
                                    (step->is_xnode_type_test ? 2U : 0U));
    sxml_status status = sxml_program_encode_atom(&encoder->body, step->origin);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)step->axis);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_program_encoder_intern_type(encoder, step->node_test, &node_test_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, node_test_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(&encoder->body, flags);
    }
    return status;
}

static sxml_status decode_step(sxml_program_decoder *decoder, sxml_ir_step *step) {
    memset(step, 0, sizeof(*step));
    uint8_t axis_byte = 0;
    uint32_t node_test_id = 0;
    uint8_t flags = 0;
    sxml_status status = sxml_program_decode_atom(&decoder->reader, &step->origin);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&decoder->reader, &axis_byte);
    }
    if (status == SXML_STATUS_OK && axis_byte > (uint8_t)SXML_AXIS_PRECEDING_OR_SELF) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    step->axis = (sxml_axis)axis_byte;
    if (status == SXML_STATUS_OK) {
        status = sxml_program_read_uint32_var(&decoder->reader, &node_test_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_program_decoder_resolve_type(decoder, node_test_id, &step->node_test);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(&decoder->reader, &flags);
    }
    step->has_qualified_name_test = (flags & 1U) != 0;
    step->is_xnode_type_test = (flags & 2U) != 0;
    return status;
}

/* ----------------------------------------------------- Bytecode encoder */

static sxml_status encode_leaf_descriptors(sxml_program_encoder *encoder,
                                           const sxml_bytecode_program *program) {
    /* Atom lists. */
    sxml_status status = sxml_binary_write_varuint(&encoder->body, program->atom_list_count);
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->atom_list_count;
         entry_index += 1U) {
        status = sxml_binary_write_varuint(&encoder->body,
                                           program->atom_lists[entry_index].first_atom_index);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               program->atom_lists[entry_index].atom_count);
        }
    }

    /* Binaries. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->binary_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->binary_count;
         entry_index += 1U) {
        const sxml_ir_binary *binary = &program->binaries[entry_index];
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)binary->operator);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_atom(&encoder->body, binary->left_operand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_atom(&encoder->body, binary->right_operand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, binary->namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, binary->namespace_bindings.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, binary->module_number);
        }
    }

    /* Lookups. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->lookup_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->lookup_count;
         entry_index += 1U) {
        status = sxml_program_encode_atom(&encoder->body, program->lookups[entry_index].value);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_atom(&encoder->body, program->lookups[entry_index].key);
        }
    }

    /* Steps. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->step_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->step_count;
         entry_index += 1U) {
        status = encode_step(encoder, &program->steps[entry_index]);
    }

    /* Casts. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->cast_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->cast_count;
         entry_index += 1U) {
        const sxml_ir_cast *cast = &program->casts[entry_index];
        uint32_t target_id = 0;
        status = sxml_program_encode_atom(&encoder->body, cast->value);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encoder_intern_type(encoder, cast->target_type, &target_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, target_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, cast->allows_empty ? 1U : 0U);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, cast->namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, cast->namespace_bindings.namespace_binding_count);
        }
    }

    /* Type tests. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->type_test_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->type_test_count;
         entry_index += 1U) {
        status = sxml_program_encode_atom(&encoder->body, program->type_tests[entry_index].value);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_sequence_type(
                encoder, program->type_tests[entry_index].sequence_type);
        }
    }

    /* Coercions (guard is recomputed on load by sxml_ir_unit_seal_bytecode). */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->coercion_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->coercion_count;
         entry_index += 1U) {
        const sxml_ir_coercion *coercion = &program->coercions[entry_index];
        status = sxml_program_encode_atom(&encoder->body, coercion->value);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_sequence_type(encoder, coercion->sequence_type);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)coercion->role);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, coercion->is_identity ? 1U : 0U);
        }
    }

    /* Map constructors. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->map_constructor_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->map_constructor_count; entry_index += 1U) {
        status = sxml_binary_write_varuint(
            &encoder->body, program->map_constructors[entry_index].first_map_entry_index);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, program->map_constructors[entry_index].map_entry_count);
        }
    }

    /* Array constructors. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->array_constructor_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->array_constructor_count;
         entry_index += 1U) {
        const sxml_ir_array_constructor *array = &program->array_constructors[entry_index];
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)array->array_form);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, array->members.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, array->members.atom_count);
        }
    }

    /* Function references. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->function_reference_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->function_reference_count;
         entry_index += 1U) {
        const sxml_ir_function_reference *reference = &program->function_references[entry_index];
        uint32_t signature_id = 0;
        status = sxml_program_encode_function_target(encoder, reference->target);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, reference->arity);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encoder_intern_type(encoder, reference->signature, &signature_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, signature_id);
        }
    }

    /* Raises. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->raise_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->raise_count;
         entry_index += 1U) {
        const sxml_ir_raise *raise = &program->raises[entry_index];
        status = sxml_binary_write_varuint(&encoder->body, (uint64_t)raise->error_status);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(&encoder->body, raise->error_code.namespace_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(&encoder->body, raise->error_code.local_name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(&encoder->body, raise->error_code.namespace_prefix);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_view(&encoder->body, raise->description);
        }
    }
    return status;
}

static sxml_status encode_structured_descriptors(sxml_program_encoder *encoder,
                                                 const sxml_bytecode_program *program) {
    /* Static calls. */
    sxml_status status = sxml_binary_write_varuint(&encoder->body, program->static_call_count);
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->static_call_count; entry_index += 1U) {
        const sxml_bytecode_static_call *entry = &program->static_calls[entry_index];
        status = sxml_program_encode_function_target(encoder, entry->call.target);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               entry->call.arguments.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->call.arguments.atom_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->call.module_number);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, entry->call.namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, entry->call.namespace_bindings.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->item_demand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->deferred_input.value);
        }
    }

    /* Dynamic calls. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->dynamic_call_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->dynamic_call_count; entry_index += 1U) {
        const sxml_bytecode_dynamic_call *entry = &program->dynamic_calls[entry_index];
        status = sxml_program_encode_atom(&encoder->body, entry->call.function_item);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               entry->call.arguments.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->call.arguments.atom_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->item_demand);
        }
    }

    /* Maps. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->map_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->map_count;
         entry_index += 1U) {
        const sxml_bytecode_map *entry = &program->maps[entry_index];
        const uint8_t bool_flags = (uint8_t)((entry->is_navigational ? 1U : 0U) |
                                             (entry->has_direct_step ? 2U : 0U));
        status = sxml_program_encode_atom(&encoder->body, entry->input);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_focus(&encoder->body, entry->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->body_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->body_end_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->item_demand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, bool_flags);
        }
        if (status == SXML_STATUS_OK && entry->has_direct_step) {
            status = encode_step(encoder, &entry->direct_step);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, entry->direct_step_item_demand);
            }
        }
    }

    /* Filters. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->filter_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->filter_count;
         entry_index += 1U) {
        const sxml_bytecode_filter *entry = &program->filters[entry_index];
        const uint8_t bool_flags = (uint8_t)((entry->has_nonempty_deferred_input ? 1U : 0U) |
                                             (entry->evaluates_once_with_size ? 2U : 0U));
        status = sxml_program_encode_atom(&encoder->body, entry->input);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_focus(&encoder->body, entry->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->predicate_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->index_key_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->index_probe_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)entry->index_key_operator);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->item_demand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->deferred_input.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, bool_flags);
        }
    }

    /* Quantifieds. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->quantified_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->quantified_count; entry_index += 1U) {
        const sxml_bytecode_quantified *entry = &program->quantifieds[entry_index];
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)entry->quantifier);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_atom(&encoder->body, entry->input);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->variable.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->condition_pc);
        }
    }

    /* Sorts & sort keys. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->sort_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->sort_count;
         entry_index += 1U) {
        const sxml_bytecode_sort *entry = &program->sorts[entry_index];
        status = sxml_program_encode_atom(&encoder->body, entry->input);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_focus(&encoder->body, entry->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->first_sort_key_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->sort_key_count);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->sort_key_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->sort_key_count; entry_index += 1U) {
        const sxml_bytecode_sort_key *key = &program->sort_keys[entry_index];
        const uint8_t key_flags =
            (uint8_t)(((key->direction == SXML_IR_SORT_DIRECTION_DESCENDING) ? 1U : 0U) |
                      ((key->empty_order == SXML_IR_EMPTY_ORDER_GREATEST) ? 2U : 0U) |
                      (key->is_composite ? 4U : 0U));
        status = sxml_binary_write_varuint(&encoder->body, key->key_pc);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, key_flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_atom(&encoder->body, key->collation);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_atom(&encoder->body, key->order);
        }
    }

    /* Try/catches & catch clauses. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->try_catch_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->try_catch_count; entry_index += 1U) {
        const sxml_bytecode_try_catch *entry = &program->try_catches[entry_index];
        status = sxml_binary_write_varuint(&encoder->body, entry->body_pc);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->first_catch_clause_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->catch_clause_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->finally_pc);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->catch_clause_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->catch_clause_count; entry_index += 1U) {
        const sxml_bytecode_catch_clause *clause = &program->catch_clauses[entry_index];
        status = sxml_binary_write_varuint(&encoder->body, clause->error_tests.first_name_test_index);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, clause->error_tests.name_test_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, clause->error_details.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, clause->handler_pc);
        }
    }

    /* Node constructors. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->node_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->node_count;
         entry_index += 1U) {
        const sxml_bytecode_node *entry = &program->nodes[entry_index];
        const sxml_ir_node_construction *node = &entry->node_construction;
        status = sxml_binary_write_uint8(&encoder->body, (uint8_t)entry->node_kind);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_atom(&encoder->body, node->name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_atom(&encoder->body, node->value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, node->namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               node->namespace_bindings.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(
                &encoder->body, node->name_namespaces.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               node->name_namespaces.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, node->construction_flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, node->module_number);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->content_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, entry->content_is_sequence ? 1U : 0U);
        }
        if (status == SXML_STATUS_OK && entry->content_is_sequence) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               entry->content_atoms.first_atom_index);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_write_varuint(&encoder->body, entry->content_atoms.atom_count);
            }
        }
    }

    /* Apply templates. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->apply_template_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->apply_template_count; entry_index += 1U) {
        const sxml_ir_apply_templates *apply = &program->apply_templates[entry_index];
        status = sxml_program_encode_atom(&encoder->body, apply->select);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_focus(&encoder->body, apply->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, apply->mode.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)apply->rule_search);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_atom(&encoder->body, apply->parameters);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_atom(&encoder->body, apply->tunnel_parameters);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_atom(&encoder->body, apply->separator);
        }
    }

    /* Streams (1-based; index 0 is sentinel). */
    const uint32_t stream_entries = program->stream_count > 1U ? program->stream_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, stream_entries);
    }
    for (uint32_t entry_index = 1U; status == SXML_STATUS_OK && entry_index < program->stream_count;
         entry_index += 1U) {
        const sxml_bytecode_stream *entry = &program->streams[entry_index];
        const sxml_ir_stream *stream = &entry->stream;
        uint32_t node_test_id = 0;
        status = sxml_program_encode_atom(&encoder->body, stream->origin);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, (uint8_t)stream->axis);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encoder_intern_type(encoder, stream->node_test, &node_test_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, node_test_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_focus(&encoder->body, stream->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->position_counter.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->fold.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->accumulators.initial.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->accumulators.start.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->accumulators.end.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->accumulators.descend.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, stream->accumulators.capture.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->predicate_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->body_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->child_stream_index);
        }
    }

    /* Merges & merge streams. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->merge_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->merge_count;
         entry_index += 1U) {
        const sxml_bytecode_merge *entry = &program->merges[entry_index];
        status = sxml_program_encode_atom(&encoder->body, entry->tuples);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->first_merge_stream_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->merge_stream_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->heads.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->order_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_focus(&encoder->body, entry->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->body_pc);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->merge_stream_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->merge_stream_count; entry_index += 1U) {
        status = sxml_program_encode_atom(&encoder->body, program->merge_streams[entry_index].anchors);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               program->merge_streams[entry_index].stream_index);
        }
    }

    /* Defers. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->defer_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->defer_count;
         entry_index += 1U) {
        const sxml_bytecode_defer *entry = &program->defers[entry_index];
        const uint8_t flags = (uint8_t)((entry->has_single_reader ? 1U : 0U) |
                                        (entry->producer_can_yield ? 2U : 0U));
        status = sxml_binary_write_varuint(&encoder->body, entry->bound_pc);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry->item_demand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, flags);
        }
    }

    /* Plan hooks (PC bounds only; source_expression is 0 in format-2 images). */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->plan_hook_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->plan_hook_count; entry_index += 1U) {
        const sxml_bytecode_plan_hook *hook = &program->plan_hooks[entry_index];
        status = sxml_binary_write_varuint(&encoder->body, hook->skip_pc);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, hook->forward_continuation_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, hook->register_continuation_pc);
        }
    }
    return status;
}

sxml_status sxml_program_encode_bytecode(sxml_program_encoder *encoder,
                                         const sxml_bytecode_program *program) {
    if (encoder == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (program == NULL) {
        return sxml_binary_write_uint8(&encoder->body, 0U);
    }
    sxml_status status = sxml_binary_write_uint8(&encoder->body, 1U);

    /* Instructions (1-based; index 0 is NOP sentinel). */
    const uint32_t instruction_entries =
        program->instruction_count > 1U ? program->instruction_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, instruction_entries);
    }
    for (uint32_t instruction_number = 1U;
         status == SXML_STATUS_OK && instruction_number < program->instruction_count;
         instruction_number += 1U) {
        const sxml_bytecode_instruction instruction = program->instructions[instruction_number];
        status = sxml_binary_write_uint8(&encoder->body, instruction.opcode);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(&encoder->body, instruction.flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint16(&encoder->body, instruction.destination);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint32(&encoder->body, instruction.operand);
        }
    }

    /* Functions (1-based). */
    const uint32_t function_entries =
        program->function_count > 1U ? program->function_count - 1U : 0U;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, function_entries);
    }
    for (uint32_t function_index = 1U;
         status == SXML_STATUS_OK && function_index < program->function_count;
         function_index += 1U) {
        const sxml_bytecode_function function = program->functions[function_index];
        status = sxml_binary_write_varuint(&encoder->body, function.entry_pc);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, function.first_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, function.instruction_count);
        }
    }

    /* Out-of-band source spans (sorted by pc). */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->span_count);
    }
    for (uint32_t span_index = 0; status == SXML_STATUS_OK && span_index < program->span_count;
         span_index += 1U) {
        const sxml_bytecode_span_entry span = program->spans[span_index];
        status = sxml_binary_write_varuint(&encoder->body, span.pc);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, span.module_number);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_encode_source_span(&encoder->body, span.source_span);
        }
    }

    /* Branches. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->branch_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->branch_count;
         entry_index += 1U) {
        status = sxml_program_encode_atom(&encoder->body, program->branches[entry_index].condition);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               program->branches[entry_index].else_pc);
        }
    }

    /* Switches & switch cases. */
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->switch_count);
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->switch_count;
         entry_index += 1U) {
        const sxml_bytecode_switch entry = program->switches[entry_index];
        status = sxml_program_encode_atom(&encoder->body, entry.input);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry.default_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry.first_case_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, entry.case_count);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder->body, program->switch_case_count);
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->switch_case_count; entry_index += 1U) {
        uint32_t name_id = 0;
        status = sxml_program_encoder_intern_name(
            encoder, program->switch_cases[entry_index].name, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body, name_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_varuint(&encoder->body,
                                               program->switch_cases[entry_index].target_pc);
        }
    }

    if (status == SXML_STATUS_OK) {
        status = encode_leaf_descriptors(encoder, program);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_structured_descriptors(encoder, program);
    }
    return status;
}

/* ----------------------------------------------------- Bytecode decoder */

static void sift_down_switch_cases(sxml_bytecode_switch_case *cases, size_t start_index,
                                   size_t count) {
    size_t root = start_index;
    while (root * 2U + 1U < count) {
        size_t child = root * 2U + 1U;
        if (child + 1U < count && cases[child].name.index < cases[child + 1U].name.index) {
            child += 1U;
        }
        if (cases[root].name.index >= cases[child].name.index) {
            break;
        }
        const sxml_bytecode_switch_case swap = cases[root];
        cases[root] = cases[child];
        cases[child] = swap;
        root = child;
    }
}

static sxml_status sort_switch_cases(sxml_bytecode_program *program) {
    for (uint32_t switch_index = 0; switch_index < program->switch_count; switch_index += 1U) {
        const sxml_bytecode_switch entry = program->switches[switch_index];
        if (entry.case_count <= 1U) {
            continue;
        }
        if (entry.first_case_index > program->switch_case_count ||
            entry.case_count > program->switch_case_count - entry.first_case_index) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        sxml_bytecode_switch_case *cases = program->switch_cases + entry.first_case_index;
        const size_t count = entry.case_count;
        /* Iterative heapsort (O(n log n), zero C recursion, D71). */
        for (size_t offset = count / 2U; offset > 0U; offset -= 1U) {
            sift_down_switch_cases(cases, offset - 1U, count);
        }
        for (size_t heap_end = count - 1U; heap_end > 0U; heap_end -= 1U) {
            const sxml_bytecode_switch_case swap = cases[0];
            cases[0] = cases[heap_end];
            cases[heap_end] = swap;
            sift_down_switch_cases(cases, 0U, heap_end);
        }
        for (size_t case_index = 1U; case_index < count; case_index += 1U) {
            if (cases[case_index - 1U].name.index >= cases[case_index].name.index) {
                return SXML_STATUS_MALFORMED_INPUT;
            }
        }
    }
    return SXML_STATUS_OK;
}

typedef struct bytecode_decode_target {
    sxml_ir_unit *unit;
    sxml_bytecode_program *program;
} bytecode_decode_target;

static sxml_status decode_leaf_descriptors(sxml_program_decoder *decoder,
                                           bytecode_decode_target target) {
    sxml_bytecode_program *program = target.program;
    const sxml_allocator allocator = program->allocator;
    void *memory = NULL;

    /* Atom lists. */
    sxml_status status = read_bounded_count(&decoder->reader, &program->atom_list_count);
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_atom_list),
                                        .element_alignment = alignof(sxml_ir_atom_list),
                                        .element_count = program->atom_list_count},
            &memory);
        program->atom_lists = (sxml_ir_atom_list *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->atom_list_count;
         entry_index += 1U) {
        status = sxml_program_read_uint32_var(&decoder->reader,
                                              &program->atom_lists[entry_index].first_atom_index);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader,
                                                  &program->atom_lists[entry_index].atom_count);
        }
    }

    /* Binaries. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->binary_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_binary),
                                        .element_alignment = alignof(sxml_ir_binary),
                                        .element_count = program->binary_count},
            &memory);
        program->binaries = (sxml_ir_binary *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->binary_count;
         entry_index += 1U) {
        sxml_ir_binary *binary = &program->binaries[entry_index];
        uint8_t operator_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &operator_byte);
        if (status == SXML_STATUS_OK &&
            operator_byte > (uint8_t)SXML_IR_BINARY_OPERATOR_CONCATENATE) {
            status = SXML_STATUS_MALFORMED_INPUT;
        } else if (status == SXML_STATUS_OK) {
            binary->operator = (sxml_ir_binary_operator)operator_byte;
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_atom(&decoder->reader, &binary->left_operand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_atom(&decoder->reader, &binary->right_operand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &binary->namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &binary->namespace_bindings.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &binary->module_number);
        }
    }

    /* Lookups. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->lookup_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_lookup),
                                        .element_alignment = alignof(sxml_ir_lookup),
                                        .element_count = program->lookup_count},
            &memory);
        program->lookups = (sxml_ir_lookup *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->lookup_count;
         entry_index += 1U) {
        status = sxml_program_decode_atom(&decoder->reader, &program->lookups[entry_index].value);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_atom(&decoder->reader, &program->lookups[entry_index].key);
        }
    }

    /* Steps. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->step_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_step),
                                        .element_alignment = alignof(sxml_ir_step),
                                        .element_count = program->step_count},
            &memory);
        program->steps = (sxml_ir_step *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->step_count;
         entry_index += 1U) {
        status = decode_step(decoder, &program->steps[entry_index]);
    }

    /* Casts. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->cast_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_cast),
                                        .element_alignment = alignof(sxml_ir_cast),
                                        .element_count = program->cast_count},
            &memory);
        program->casts = (sxml_ir_cast *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->cast_count;
         entry_index += 1U) {
        sxml_ir_cast *cast = &program->casts[entry_index];
        uint32_t target_id = 0;
        uint8_t allows_empty = 0;
        status = sxml_program_decode_atom(&decoder->reader, &cast->value);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &target_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_type(decoder, target_id, &cast->target_type);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &allows_empty);
        }
        cast->allows_empty = allows_empty != 0;
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &cast->namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &cast->namespace_bindings.namespace_binding_count);
        }
    }

    /* Type tests. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->type_test_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_type_test),
                                        .element_alignment = alignof(sxml_ir_type_test),
                                        .element_count = program->type_test_count},
            &memory);
        program->type_tests = (sxml_ir_type_test *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->type_test_count;
         entry_index += 1U) {
        status = sxml_program_decode_atom(&decoder->reader, &program->type_tests[entry_index].value);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_sequence_type(
                decoder, &program->type_tests[entry_index].sequence_type);
        }
    }

    /* Coercions. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->coercion_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_coercion),
                                        .element_alignment = alignof(sxml_ir_coercion),
                                        .element_count = program->coercion_count},
            &memory);
        program->coercions = (sxml_ir_coercion *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->coercion_count;
         entry_index += 1U) {
        sxml_ir_coercion *coercion = &program->coercions[entry_index];
        uint8_t role_byte = 0;
        uint8_t identity_byte = 0;
        status = sxml_program_decode_atom(&decoder->reader, &coercion->value);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_sequence_type(decoder, &coercion->sequence_type);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &role_byte);
        }
        if (status == SXML_STATUS_OK && role_byte > (uint8_t)SXML_IR_COERCION_ROLE_XSLT_BINDING) {
            status = SXML_STATUS_MALFORMED_INPUT;
        } else if (status == SXML_STATUS_OK) {
            coercion->role = (sxml_ir_coercion_role)role_byte;
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &identity_byte);
        }
        coercion->is_identity = identity_byte != 0;
    }

    /* Map constructors. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->map_constructor_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_map_entry_list),
                                        .element_alignment = alignof(sxml_ir_map_entry_list),
                                        .element_count = program->map_constructor_count},
            &memory);
        program->map_constructors = (sxml_ir_map_entry_list *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->map_constructor_count; entry_index += 1U) {
        status = sxml_program_read_uint32_var(
            &decoder->reader, &program->map_constructors[entry_index].first_map_entry_index);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &program->map_constructors[entry_index].map_entry_count);
        }
    }

    /* Array constructors. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->array_constructor_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_array_constructor),
                                        .element_alignment = alignof(sxml_ir_array_constructor),
                                        .element_count = program->array_constructor_count},
            &memory);
        program->array_constructors = (sxml_ir_array_constructor *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->array_constructor_count;
         entry_index += 1U) {
        sxml_ir_array_constructor *array = &program->array_constructors[entry_index];
        uint8_t form_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &form_byte);
        if (status == SXML_STATUS_OK && form_byte > (uint8_t)SXML_IR_ARRAY_FORM_CURLY) {
            status = SXML_STATUS_MALFORMED_INPUT;
        } else if (status == SXML_STATUS_OK) {
            array->array_form = (sxml_ir_array_form)form_byte;
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader,
                                                  &array->members.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &array->members.atom_count);
        }
    }

    /* Function references. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->function_reference_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_function_reference),
                                        .element_alignment = alignof(sxml_ir_function_reference),
                                        .element_count = program->function_reference_count},
            &memory);
        program->function_references = (sxml_ir_function_reference *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->function_reference_count;
         entry_index += 1U) {
        sxml_ir_function_reference *reference = &program->function_references[entry_index];
        uint32_t signature_id = 0;
        status = sxml_program_decode_function_target(decoder, &reference->target);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &reference->arity);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &signature_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_type(decoder, signature_id, &reference->signature);
        }
    }

    /* Raises. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->raise_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_raise),
                                        .element_alignment = alignof(sxml_ir_raise),
                                        .element_count = program->raise_count},
            &memory);
        program->raises = (sxml_ir_raise *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->raise_count;
         entry_index += 1U) {
        sxml_ir_raise *raise = &program->raises[entry_index];
        uint32_t error_status_value = 0;
        sxml_byte_view uri_view = {.bytes = NULL, .byte_count = 0};
        sxml_byte_view local_view = {.bytes = NULL, .byte_count = 0};
        sxml_byte_view prefix_view = {.bytes = NULL, .byte_count = 0};
        sxml_byte_view description_view = {.bytes = NULL, .byte_count = 0};
        status = sxml_program_read_uint32_var(&decoder->reader, &error_status_value);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_view(&decoder->reader, &uri_view);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_view(&decoder->reader, &local_view);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_view(&decoder->reader, &prefix_view);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_view(&decoder->reader, &description_view);
        }
        raise->error_status = (sxml_status)error_status_value;
        if (status == SXML_STATUS_OK) {
            status = sxml_ir_unit_intern_text(target.unit, uri_view,
                                              &raise->error_code.namespace_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_ir_unit_intern_text(target.unit, local_view,
                                              &raise->error_code.local_name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_ir_unit_intern_text(target.unit, prefix_view,
                                              &raise->error_code.namespace_prefix);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_ir_unit_intern_text(target.unit, description_view, &raise->description);
        }
    }
    return status;
}

static sxml_status decode_structured_descriptors(sxml_program_decoder *decoder,
                                                 sxml_bytecode_program *program) {
    const sxml_allocator allocator = program->allocator;
    void *memory = NULL;

    /* Static calls. */
    sxml_status status = read_bounded_count(&decoder->reader, &program->static_call_count);
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_static_call),
                                        .element_alignment = alignof(sxml_bytecode_static_call),
                                        .element_count = program->static_call_count},
            &memory);
        program->static_calls = (sxml_bytecode_static_call *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->static_call_count; entry_index += 1U) {
        sxml_bytecode_static_call *entry = &program->static_calls[entry_index];
        status = sxml_program_decode_function_target(decoder, &entry->call.target);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader,
                                                  &entry->call.arguments.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader,
                                                  &entry->call.arguments.atom_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->call.module_number);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &entry->call.namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &entry->call.namespace_bindings.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_varuint(&decoder->reader, &entry->item_demand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->deferred_input.value);
        }
    }

    /* Dynamic calls. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->dynamic_call_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_dynamic_call),
                                        .element_alignment = alignof(sxml_bytecode_dynamic_call),
                                        .element_count = program->dynamic_call_count},
            &memory);
        program->dynamic_calls = (sxml_bytecode_dynamic_call *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->dynamic_call_count; entry_index += 1U) {
        sxml_bytecode_dynamic_call *entry = &program->dynamic_calls[entry_index];
        status = sxml_program_decode_atom(&decoder->reader, &entry->call.function_item);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader,
                                                  &entry->call.arguments.first_atom_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader,
                                                  &entry->call.arguments.atom_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_varuint(&decoder->reader, &entry->item_demand);
        }
    }

    /* Maps. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->map_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_map),
                                        .element_alignment = alignof(sxml_bytecode_map),
                                        .element_count = program->map_count},
            &memory);
        program->maps = (sxml_bytecode_map *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->map_count;
         entry_index += 1U) {
        sxml_bytecode_map *entry = &program->maps[entry_index];
        uint8_t bool_flags = 0;
        status = sxml_program_decode_atom(&decoder->reader, &entry->input);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_focus(&decoder->reader, &entry->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->body_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->body_end_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_varuint(&decoder->reader, &entry->item_demand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &bool_flags);
        }
        entry->is_navigational = (bool_flags & 1U) != 0;
        entry->has_direct_step = (bool_flags & 2U) != 0;
        if (status == SXML_STATUS_OK && entry->has_direct_step) {
            status = decode_step(decoder, &entry->direct_step);
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_varuint(&decoder->reader,
                                                  &entry->direct_step_item_demand);
            }
        }
    }

    /* Filters. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->filter_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_filter),
                                        .element_alignment = alignof(sxml_bytecode_filter),
                                        .element_count = program->filter_count},
            &memory);
        program->filters = (sxml_bytecode_filter *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->filter_count;
         entry_index += 1U) {
        sxml_bytecode_filter *entry = &program->filters[entry_index];
        uint8_t operator_byte = 0;
        uint8_t bool_flags = 0;
        status = sxml_program_decode_atom(&decoder->reader, &entry->input);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_focus(&decoder->reader, &entry->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->predicate_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->index_key_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->index_probe_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &operator_byte);
        }
        if (status == SXML_STATUS_OK &&
            operator_byte > (uint8_t)SXML_IR_BINARY_OPERATOR_CONCATENATE) {
            status = SXML_STATUS_MALFORMED_INPUT;
        } else if (status == SXML_STATUS_OK) {
            entry->index_key_operator = (sxml_ir_binary_operator)operator_byte;
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_varuint(&decoder->reader, &entry->item_demand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->deferred_input.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &bool_flags);
        }
        entry->has_nonempty_deferred_input = (bool_flags & 1U) != 0;
        entry->evaluates_once_with_size = (bool_flags & 2U) != 0;
    }

    /* Quantifieds. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->quantified_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_quantified),
                                        .element_alignment = alignof(sxml_bytecode_quantified),
                                        .element_count = program->quantified_count},
            &memory);
        program->quantifieds = (sxml_bytecode_quantified *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->quantified_count; entry_index += 1U) {
        sxml_bytecode_quantified *entry = &program->quantifieds[entry_index];
        uint8_t quantifier_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &quantifier_byte);
        if (status == SXML_STATUS_OK && quantifier_byte > (uint8_t)SXML_IR_QUANTIFIER_EVERY) {
            status = SXML_STATUS_MALFORMED_INPUT;
        } else if (status == SXML_STATUS_OK) {
            entry->quantifier = (sxml_ir_quantifier)quantifier_byte;
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_atom(&decoder->reader, &entry->input);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->variable.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->condition_pc);
        }
    }

    /* Sorts & sort keys. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->sort_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_sort),
                                        .element_alignment = alignof(sxml_bytecode_sort),
                                        .element_count = program->sort_count},
            &memory);
        program->sorts = (sxml_bytecode_sort *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->sort_count;
         entry_index += 1U) {
        sxml_bytecode_sort *entry = &program->sorts[entry_index];
        status = sxml_program_decode_atom(&decoder->reader, &entry->input);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_focus(&decoder->reader, &entry->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->first_sort_key_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->sort_key_count);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->sort_key_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_sort_key),
                                        .element_alignment = alignof(sxml_bytecode_sort_key),
                                        .element_count = program->sort_key_count},
            &memory);
        program->sort_keys = (sxml_bytecode_sort_key *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->sort_key_count; entry_index += 1U) {
        sxml_bytecode_sort_key *key = &program->sort_keys[entry_index];
        uint8_t key_flags = 0;
        status = sxml_program_read_uint32_var(&decoder->reader, &key->key_pc);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &key_flags);
        }
        key->direction = (key_flags & 1U) != 0 ? SXML_IR_SORT_DIRECTION_DESCENDING
                                               : SXML_IR_SORT_DIRECTION_ASCENDING;
        key->empty_order =
            (key_flags & 2U) != 0 ? SXML_IR_EMPTY_ORDER_GREATEST : SXML_IR_EMPTY_ORDER_LEAST;
        key->is_composite = (key_flags & 4U) != 0;
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_atom(&decoder->reader, &key->collation);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_atom(&decoder->reader, &key->order);
        }
    }

    /* Try/catches & catch clauses. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->try_catch_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_try_catch),
                                        .element_alignment = alignof(sxml_bytecode_try_catch),
                                        .element_count = program->try_catch_count},
            &memory);
        program->try_catches = (sxml_bytecode_try_catch *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->try_catch_count; entry_index += 1U) {
        sxml_bytecode_try_catch *entry = &program->try_catches[entry_index];
        status = sxml_program_read_uint32_var(&decoder->reader, &entry->body_pc);
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_read_uint32_var(&decoder->reader, &entry->first_catch_clause_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->catch_clause_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->finally_pc);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->catch_clause_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_catch_clause),
                                        .element_alignment = alignof(sxml_bytecode_catch_clause),
                                        .element_count = program->catch_clause_count},
            &memory);
        program->catch_clauses = (sxml_bytecode_catch_clause *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->catch_clause_count; entry_index += 1U) {
        sxml_bytecode_catch_clause *clause = &program->catch_clauses[entry_index];
        status = sxml_program_read_uint32_var(&decoder->reader,
                                              &clause->error_tests.first_name_test_index);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader,
                                                  &clause->error_tests.name_test_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &clause->error_details.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &clause->handler_pc);
        }
    }

    /* Node constructors. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->node_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_node),
                                        .element_alignment = alignof(sxml_bytecode_node),
                                        .element_count = program->node_count},
            &memory);
        program->nodes = (sxml_bytecode_node *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->node_count;
         entry_index += 1U) {
        sxml_bytecode_node *entry = &program->nodes[entry_index];
        sxml_ir_node_construction *node = &entry->node_construction;
        uint8_t kind_byte = 0;
        uint8_t seq_byte = 0;
        status = sxml_binary_read_uint8(&decoder->reader, &kind_byte);
        if (status == SXML_STATUS_OK && kind_byte >= (uint8_t)SXML_IR_EXPRESSION_KIND_COUNT) {
            status = SXML_STATUS_MALFORMED_INPUT;
        }
        entry->node_kind = (sxml_ir_expression_kind)kind_byte;
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_atom(&decoder->reader, &node->name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_atom(&decoder->reader, &node->value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &node->namespace_bindings.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &node->namespace_bindings.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &node->name_namespaces.first_namespace_binding_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &node->name_namespaces.namespace_binding_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &node->construction_flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &node->module_number);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->content_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &seq_byte);
        }
        entry->content_is_sequence = seq_byte != 0;
        if (status == SXML_STATUS_OK && entry->content_is_sequence) {
            status = sxml_program_read_uint32_var(&decoder->reader,
                                                  &entry->content_atoms.first_atom_index);
            if (status == SXML_STATUS_OK) {
                status = sxml_program_read_uint32_var(&decoder->reader,
                                                      &entry->content_atoms.atom_count);
            }
        }
    }

    /* Apply templates. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->apply_template_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_ir_apply_templates),
                                        .element_alignment = alignof(sxml_ir_apply_templates),
                                        .element_count = program->apply_template_count},
            &memory);
        program->apply_templates = (sxml_ir_apply_templates *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->apply_template_count; entry_index += 1U) {
        sxml_ir_apply_templates *apply = &program->apply_templates[entry_index];
        uint8_t search_byte = 0;
        status = sxml_program_decode_atom(&decoder->reader, &apply->select);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_focus(&decoder->reader, &apply->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &apply->mode.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &search_byte);
        }
        if (status == SXML_STATUS_OK &&
            search_byte > (uint8_t)SXML_IR_RULE_SEARCH_IMPORTED_ONLY) {
            status = SXML_STATUS_MALFORMED_INPUT;
        } else if (status == SXML_STATUS_OK) {
            apply->rule_search = (sxml_ir_rule_search)search_byte;
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_atom(&decoder->reader, &apply->parameters);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_atom(&decoder->reader, &apply->tunnel_parameters);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_atom(&decoder->reader, &apply->separator);
        }
    }

    /* Streams (1-based; index 0 is sentinel). */
    uint32_t stream_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &stream_entries);
    }
    if (status == SXML_STATUS_OK && stream_entries > 0) {
        program->stream_count = stream_entries + 1U;
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_stream),
                                        .element_alignment = alignof(sxml_bytecode_stream),
                                        .element_count = program->stream_count},
            &memory);
        program->streams = (sxml_bytecode_stream *)memory;
    }
    for (uint32_t entry_index = 1U; status == SXML_STATUS_OK && entry_index < program->stream_count;
         entry_index += 1U) {
        sxml_bytecode_stream *entry = &program->streams[entry_index];
        sxml_ir_stream *stream = &entry->stream;
        uint8_t axis_byte = 0;
        uint32_t node_test_id = 0;
        status = sxml_program_decode_atom(&decoder->reader, &stream->origin);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &axis_byte);
        }
        if (status == SXML_STATUS_OK && axis_byte > (uint8_t)SXML_AXIS_PRECEDING_OR_SELF) {
            status = SXML_STATUS_MALFORMED_INPUT;
        } else if (status == SXML_STATUS_OK) {
            stream->axis = (sxml_axis)axis_byte;
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &node_test_id);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_type(decoder, node_test_id, &stream->node_test);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_focus(&decoder->reader, &stream->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &stream->position_counter.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &stream->flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &stream->fold.value);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_read_uint32_var(&decoder->reader, &stream->accumulators.initial.value);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_read_uint32_var(&decoder->reader, &stream->accumulators.start.value);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_read_uint32_var(&decoder->reader, &stream->accumulators.end.value);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_read_uint32_var(&decoder->reader, &stream->accumulators.descend.value);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_read_uint32_var(&decoder->reader, &stream->accumulators.capture.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->predicate_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->body_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->child_stream_index);
        }
    }

    /* Merges & merge streams. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->merge_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_merge),
                                        .element_alignment = alignof(sxml_bytecode_merge),
                                        .element_count = program->merge_count},
            &memory);
        program->merges = (sxml_bytecode_merge *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->merge_count;
         entry_index += 1U) {
        sxml_bytecode_merge *entry = &program->merges[entry_index];
        status = sxml_program_decode_atom(&decoder->reader, &entry->tuples);
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_read_uint32_var(&decoder->reader, &entry->first_merge_stream_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->merge_stream_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->heads.value);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->order_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_focus(&decoder->reader, &entry->focus);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->body_pc);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->merge_stream_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_merge_stream),
                                        .element_alignment = alignof(sxml_bytecode_merge_stream),
                                        .element_count = program->merge_stream_count},
            &memory);
        program->merge_streams = (sxml_bytecode_merge_stream *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->merge_stream_count; entry_index += 1U) {
        status = sxml_program_decode_atom(&decoder->reader,
                                          &program->merge_streams[entry_index].anchors);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &program->merge_streams[entry_index].stream_index);
        }
    }

    /* Defers. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->defer_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_defer),
                                        .element_alignment = alignof(sxml_bytecode_defer),
                                        .element_count = program->defer_count},
            &memory);
        program->defers = (sxml_bytecode_defer *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < program->defer_count;
         entry_index += 1U) {
        sxml_bytecode_defer *entry = &program->defers[entry_index];
        uint8_t flags = 0;
        status = sxml_program_read_uint32_var(&decoder->reader, &entry->bound_pc);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_varuint(&decoder->reader, &entry->item_demand);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &flags);
        }
        entry->has_single_reader = (flags & 1U) != 0;
        entry->producer_can_yield = (flags & 2U) != 0;
    }

    /* Plan hooks (PC bounds only; source_expression stays 0). */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &program->plan_hook_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = allocator,
                                        .element_size = sizeof(sxml_bytecode_plan_hook),
                                        .element_alignment = alignof(sxml_bytecode_plan_hook),
                                        .element_count = program->plan_hook_count},
            &memory);
        program->plan_hooks = (sxml_bytecode_plan_hook *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < program->plan_hook_count; entry_index += 1U) {
        sxml_bytecode_plan_hook *hook = &program->plan_hooks[entry_index];
        status = sxml_program_read_uint32_var(&decoder->reader, &hook->skip_pc);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &hook->forward_continuation_pc);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_read_uint32_var(&decoder->reader, &hook->register_continuation_pc);
        }
    }
    return status;
}

sxml_status sxml_program_decode_bytecode(sxml_program_decoder *decoder, sxml_ir_unit *unit,
                                         sxml_bytecode_program **program) {
    if (decoder == NULL || unit == NULL || program == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *program = NULL;
    uint8_t has_bytecode = 0;
    sxml_status status = sxml_binary_read_uint8(&decoder->reader, &has_bytecode);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (has_bytecode == 0U) {
        return SXML_STATUS_OK;
    }
    if (has_bytecode != 1U) {
        return SXML_STATUS_MALFORMED_INPUT;
    }

    void *program_memory = NULL;
    status = sxml_allocator_allocate(
        unit->allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_bytecode_program),
                                  .alignment = alignof(sxml_bytecode_program)},
        &program_memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_bytecode_program *loaded = (sxml_bytecode_program *)program_memory;
    memset(loaded, 0, sizeof(*loaded));
    loaded->allocator = unit->allocator;
    void *memory = NULL;

    /* Instructions (1-based; index 0 is NOP sentinel). */
    uint32_t instruction_entries = 0;
    status = read_bounded_count(&decoder->reader, &instruction_entries);
    if (status == SXML_STATUS_OK) {
        loaded->instruction_count = instruction_entries + 1U;
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = loaded->allocator,
                                        .element_size = sizeof(sxml_bytecode_instruction),
                                        .element_alignment = alignof(sxml_bytecode_instruction),
                                        .element_count = loaded->instruction_count},
            &memory);
        loaded->instructions = (sxml_bytecode_instruction *)memory;
    }
    for (uint32_t instruction_number = 1U;
         status == SXML_STATUS_OK && instruction_number < loaded->instruction_count;
         instruction_number += 1U) {
        sxml_bytecode_instruction *instruction = &loaded->instructions[instruction_number];
        status = sxml_binary_read_uint8(&decoder->reader, &instruction->opcode);
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint8(&decoder->reader, &instruction->flags);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint16(&decoder->reader, &instruction->destination);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_read_uint32(&decoder->reader, &instruction->operand);
        }
    }

    /* Functions (1-based). */
    uint32_t function_entries = 0;
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &function_entries);
    }
    if (status == SXML_STATUS_OK) {
        loaded->function_count = function_entries + 1U;
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = loaded->allocator,
                                        .element_size = sizeof(sxml_bytecode_function),
                                        .element_alignment = alignof(sxml_bytecode_function),
                                        .element_count = loaded->function_count},
            &memory);
        loaded->functions = (sxml_bytecode_function *)memory;
    }
    for (uint32_t function_index = 1U;
         status == SXML_STATUS_OK && function_index < loaded->function_count;
         function_index += 1U) {
        sxml_bytecode_function *function = &loaded->functions[function_index];
        status = sxml_program_read_uint32_var(&decoder->reader, &function->entry_pc);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &function->first_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &function->instruction_count);
        }
    }

    /* Out-of-band source spans. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &loaded->span_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = loaded->allocator,
                                        .element_size = sizeof(sxml_bytecode_span_entry),
                                        .element_alignment = alignof(sxml_bytecode_span_entry),
                                        .element_count = loaded->span_count},
            &memory);
        loaded->spans = (sxml_bytecode_span_entry *)memory;
    }
    for (uint32_t span_index = 0; status == SXML_STATUS_OK && span_index < loaded->span_count;
         span_index += 1U) {
        sxml_bytecode_span_entry *span = &loaded->spans[span_index];
        status = sxml_program_read_uint32_var(&decoder->reader, &span->pc);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &span->module_number);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decode_source_span(&decoder->reader, &span->source_span);
        }
    }

    /* Branches. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &loaded->branch_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = loaded->allocator,
                                        .element_size = sizeof(sxml_bytecode_branch),
                                        .element_alignment = alignof(sxml_bytecode_branch),
                                        .element_count = loaded->branch_count},
            &memory);
        loaded->branches = (sxml_bytecode_branch *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < loaded->branch_count;
         entry_index += 1U) {
        status =
            sxml_program_decode_atom(&decoder->reader, &loaded->branches[entry_index].condition);
        if (status == SXML_STATUS_OK) {
            status =
                sxml_program_read_uint32_var(&decoder->reader, &loaded->branches[entry_index].else_pc);
        }
    }

    /* Switches & switch cases. */
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &loaded->switch_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = loaded->allocator,
                                        .element_size = sizeof(sxml_bytecode_switch),
                                        .element_alignment = alignof(sxml_bytecode_switch),
                                        .element_count = loaded->switch_count},
            &memory);
        loaded->switches = (sxml_bytecode_switch *)memory;
    }
    for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < loaded->switch_count;
         entry_index += 1U) {
        sxml_bytecode_switch *entry = &loaded->switches[entry_index];
        status = sxml_program_decode_atom(&decoder->reader, &entry->input);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->default_pc);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->first_case_index);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(&decoder->reader, &entry->case_count);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder->reader, &loaded->switch_case_count);
    }
    if (status == SXML_STATUS_OK) {
        status = allocate_zeroed_table(
            &(table_allocation_request){.allocator = loaded->allocator,
                                        .element_size = sizeof(sxml_bytecode_switch_case),
                                        .element_alignment = alignof(sxml_bytecode_switch_case),
                                        .element_count = loaded->switch_case_count},
            &memory);
        loaded->switch_cases = (sxml_bytecode_switch_case *)memory;
    }
    for (uint32_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < loaded->switch_case_count; entry_index += 1U) {
        uint32_t name_id = 0;
        status = sxml_program_read_uint32_var(&decoder->reader, &name_id);
        if (status == SXML_STATUS_OK) {
            status = sxml_program_decoder_resolve_name(
                decoder, name_id, &loaded->switch_cases[entry_index].name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_program_read_uint32_var(
                &decoder->reader, &loaded->switch_cases[entry_index].target_pc);
        }
    }

    if (status == SXML_STATUS_OK) {
        status = decode_leaf_descriptors(
            decoder, (bytecode_decode_target){.unit = unit, .program = loaded});
    }
    if (status == SXML_STATUS_OK) {
        status = decode_structured_descriptors(decoder, loaded);
    }
    if (status == SXML_STATUS_OK) {
        status = sort_switch_cases(loaded);
    }
    if (status != SXML_STATUS_OK) {
        sxml_bytecode_program_destroy(loaded);
        return status;
    }
    *program = loaded;
    return SXML_STATUS_OK;
}
