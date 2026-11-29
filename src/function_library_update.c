/*
 * fn:update (F&O 4.0, Updating nodes). Evaluate the bundled query on the
 * caller's evaluator so selection and action callbacks can be arbitrary
 * function items without nesting the evaluator in C.
 */
#include "evaluator_internal.h"
#include "function_library_core_internal.h"
#include "xquery_lower_internal.h"

static const uint8_t update_query[] = {
#include "function_library_update_query.inc"
};

static sxml_status call_keyed_root(const sxml_function_call *call,
                                   sxml_sequence *result) {
    sxml_optional_item key;
    sxml_status status = sxml_function_library_read_optional_item(call, 0, &key);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_item node = {0};
    status = sxml_json_node_make_keyed_root(
        call->item_heap,
        (sxml_json_keyed_root){.json_key = key.item,
                              .json_value = sxml_function_library_get_argument(call, 1)},
        &node);
    if (status == SXML_STATUS_OK) {
        *result = sxml_sequence_from_item(node);
    }
    return status;
}

/* Namespace fixup may change a prefix without changing the name or type. */
static sxml_status copy_prefixed_attribute(const sxml_function_call *call,
                                            const sxml_attribute_event *attribute,
                                            sxml_sequence *result) {
    const sxml_allocator allocator = sxml_item_heap_as_allocator(call->item_heap);
    sxml_arena_tree *arena = NULL;
    sxml_status status = sxml_arena_tree_create(
        allocator,
        &(sxml_arena_tree_configuration){.allocator = allocator,
                                         .item_heap = call->item_heap,
                                         .is_destroyed_when_unreferenced = true,
                                         .error_record = call->error_record},
        &arena);
    if (status == SXML_STATUS_OK) {
        const sxml_tree_builder builder = sxml_arena_tree_as_tree_builder(arena);
        status = builder.operations->add_attribute(builder.state, attribute);
    }
    sxml_tree *tree = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_finish(arena, &tree);
    }
    if (status != SXML_STATUS_OK) {
        sxml_arena_tree_destroy(arena);
        return status;
    }
    *result = sxml_sequence_from_item(sxml_node_item_make((sxml_node_reference){.tree = tree}));
    sxml_tree_release(tree);
    return SXML_STATUS_OK;
}

static sxml_status call_attribute_prefix(const sxml_function_call *call, sxml_sequence *result) {
    sxml_optional_item input;
    sxml_node_reference node;
    sxml_node_description description;
    sxml_string prefix;
    sxml_status status = sxml_function_library_read_optional_item(call, 0, &input);
    if (status == SXML_STATUS_OK) {
        status = sxml_item_get_node(input.item, &node);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_node_describe(node, &description);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_function_library_read_string_argument(call, 1, &prefix);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_attribute_event attribute = {.attribute_name = description.node_name,
                                       .type_annotation = description.type_annotation,
                                       .is_id = description.is_id,
                                       .is_idrefs = description.is_idrefs};
    status = sxml_name_pool_intern_namespace_prefix(sxml_item_heap_get_name_pool(call->item_heap),
                                                     prefix.utf8, &attribute.namespace_prefix);
    if (status == SXML_STATUS_OK) {
        status = sxml_node_get_content(node, &attribute.attribute_value);
    }
    return status == SXML_STATUS_OK ? copy_prefixed_attribute(call, &attribute, result) : status;
}

static const sxml_function_parameter keyed_root_parameters[] = {
    SXML_REQUIRED_PARAMETER("key", "xs:anyAtomicType?"),
    SXML_REQUIRED_PARAMETER("value", "item()*"),
};

static const sxml_function_parameter attribute_prefix_parameters[] = {
    SXML_REQUIRED_PARAMETER("attribute", "attribute()"),
    SXML_REQUIRED_PARAMETER("prefix", "xs:string"),
};

static const sxml_native_function update_helpers[] = {
    SXML_FUNCTION_ROW("_sxml-update-keyed-root", keyed_root_parameters, "jnode()",
                      SXML_NATIVE_FUNCTION_IS_NONDETERMINISTIC, call_keyed_root),
    SXML_FUNCTION_ROW("_sxml-update-attribute-prefix", attribute_prefix_parameters, "attribute()",
                      SXML_NATIVE_FUNCTION_IS_NONDETERMINISTIC, call_attribute_prefix),
};

typedef struct update_function_tables {
    sxml_function_table helpers;
    sxml_function_table standard;
} update_function_tables;

static sxml_status find_update_function(void *storage, const sxml_function_query *query,
                                        sxml_function_entry *entry) {
    const update_function_tables *tables = storage;
    sxml_status status = sxml_xpath_find_function(tables->helpers, query, entry);
    if (status == SXML_STATUS_OK && entry->entry_kind == SXML_FUNCTION_ENTRY_KIND_NONE) {
        status = sxml_xpath_find_function(tables->standard, query, entry);
    }
    return status;
}

static const sxml_function_table_operations update_table_operations = {
    .find_function = find_update_function,
};

typedef struct update_state {
    sxml_ir_unit *unit;
    sxml_evaluation_request evaluation;
} update_state;

static void release_update_state(void *storage) {
    update_state *state = storage;
    sxml_ir_unit_release(state->unit);
}

static sxml_status compile_update(const sxml_function_call *call, sxml_ir_unit **unit) {
    static const sxml_native_function_view helpers = SXML_LIBRARY_PART(update_helpers);
    static const sxml_native_function_view *const helper_views[] = {&helpers};
    const sxml_allocator allocator = call->dynamic_context->allocator;
    sxml_function_library *helper_library = NULL;
    sxml_status status = sxml_function_library_create(
        allocator,
        &(sxml_function_library_configuration){
            .allocator = allocator,
            .item_heap = call->item_heap,
            .parts = {.native_function_views = helper_views, .native_function_view_count = 1}},
        &helper_library);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    update_function_tables tables = {
        .helpers = sxml_function_library_as_table(helper_library),
        .standard = call->dynamic_context->function_table,
    };
    const sxml_xpath_static_context context = {
        .item_heap = call->item_heap,
        .allocator = allocator,
        .function_table = {.state = &tables, .operations = &update_table_operations},
        .constructs_untyped_elements = true,
    };
    status = sxml_xquery_compile(
        &(sxml_xpath_compile_request){
            .expression_text = {.bytes = update_query, .byte_count = sizeof update_query},
            .source_name = SXML_BYTE_VIEW_INITIALIZER("fn:update implementation"),
            .static_context = &context,
            .error_record = call->error_record,
        },
        unit);
    sxml_function_library_destroy(helper_library);
    return status;
}

static sxml_status step_update(const sxml_native_step_request *request,
                               sxml_native_step *step) {
    update_state *state = request->state;
    sxml_sequence *implementation = &request->call->dynamic_context->update_implementation;
    if (request->step_number == 0) {
        if (sxml_sequence_get_representation(*implementation) ==
            SXML_SEQUENCE_REPRESENTATION_EMPTY) {
            const sxml_status status = compile_update(request->call, &state->unit);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            state->evaluation = (sxml_evaluation_request){.unit = state->unit};
            *step = (sxml_native_step){.step_kind = SXML_NATIVE_STEP_KIND_EVALUATE_UNIT,
                                       .unit_evaluation = &state->evaluation};
            return SXML_STATUS_OK;
        }
    } else if (request->step_number == 1 && state->unit != NULL) {
        *implementation = request->call_result;
    } else {
        *step = (sxml_native_step){.step_kind = SXML_NATIVE_STEP_KIND_FINISH,
                                   .result = request->call_result};
        return SXML_STATUS_OK;
    }
    *step = (sxml_native_step){.step_kind = SXML_NATIVE_STEP_KIND_CALL,
                               .function_item = implementation->content,
                               .arguments = request->call->arguments};
    return SXML_STATUS_OK;
}

static const sxml_resumable_native_body update_body = {
    .step = step_update,
    .release_state = release_update_state,
    .state_byte_count = sizeof(update_state),
    .state_alignment = alignof(update_state),
};

static const sxml_function_parameter update_parameters[] = {
    SXML_REQUIRED_PARAMETER("value", "(node() | map(*) | array(*))"),
    SXML_REQUIRED_PARAMETER("select", "fn($node as node()) as node()*"),
    SXML_REQUIRED_PARAMETER("actions",
        "map(enum('delete', 'replace', 'replace-value', 'rename', 'insert-before', 'insert-after'), item()*)"),
};

static const sxml_native_function update_functions[] = {
    {.function_namespace = SXML_NAMESPACE_FUNCTIONS,
     .properties = SXML_NATIVE_FUNCTION_CALLS_FUNCTION_ITEMS |
                   SXML_NATIVE_FUNCTION_IS_NONDETERMINISTIC |
                   SXML_NATIVE_FUNCTION_USES_DYNAMIC_CONTEXT,
     .local_name = SXML_BYTE_VIEW_INITIALIZER("update"),
     .parameters = {update_parameters, sizeof update_parameters / sizeof update_parameters[0]},
     .result_type = SXML_BYTE_VIEW_INITIALIZER("(node() | map(*) | array(*))"),
     .resumable_body = &update_body},
};

const sxml_native_function_view sxml_function_library_update =
    SXML_LIBRARY_PART(update_functions);
