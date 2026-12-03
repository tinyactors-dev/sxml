/* Resolve system property values for a running SXML processor. */
#include "system_property_internal.h"

#include "evaluator_internal.h"
#include "function_library_internal.h"
#include "processor_internal.h"
#include "sxml/version.h"

/* A KNOWN_FUNCTION property describes a function in the static context
   (F&O 4.0, 17.1.9). In XSLT, the processor's table is the fallback
   for the stylesheet's own table (src/xslt_key.c). */
static sxml_status read_known_function(const sxml_function_call *call,
                                        const sxml_system_property_function *function,
                                        sxml_atomic_datum *datum) {
    datum->datum_details.boolean = false;
    const sxml_dynamic_context *context = call->dynamic_context;
    if (context == NULL) {
        return SXML_STATUS_OK;
    }
    const sxml_ir_static_context *static_context = sxml_dynamic_context_get_static_context(context);
    const sxml_evaluation_environment *environment =
        sxml_processor_get_evaluation_environment(context);
    const sxml_function_table tables[] = {
        context->function_table,
        static_context != NULL && static_context->package_number != 0 && environment != NULL
            ? sxml_processor_get_function_table(environment->processor)
            : (sxml_function_table){.state = NULL, .operations = NULL},
    };
    sxml_name_identifier name = {.index = 0};
    sxml_status status = sxml_name_pool_intern_name(
        sxml_item_heap_get_name_pool(call->item_heap),
        &(sxml_name_request){
            .namespace_uri = sxml_well_known_namespace_identifier(function->function_namespace),
            .local_name = function->local_name},
        &name);
    for (size_t index = 0; status == SXML_STATUS_OK && index < sizeof(tables) / sizeof(tables[0]);
         index += 1) {
        if (tables[index].operations == NULL) {
            continue;
        }
        sxml_function_entry entry = {.entry_kind = SXML_FUNCTION_ENTRY_KIND_NONE};
        status = sxml_function_table_find(
            tables[index], &(sxml_function_query){.function_name = name, .arity = function->arity},
            &entry);
        if (status == SXML_STATUS_OK && entry.entry_kind != SXML_FUNCTION_ENTRY_KIND_NONE) {
            datum->datum_details.boolean = true;
            break;
        }
    }
    return status;
}

sxml_status sxml_system_property_read_value(const sxml_function_call *call,
                                             const sxml_system_property *property,
                                             sxml_atomic_datum *datum) {
    *datum = property->value;
    switch (property->value_kind) {
    case SXML_SYSTEM_PROPERTY_VALUE_GIVEN:
        break;
    case SXML_SYSTEM_PROPERTY_VALUE_KNOWN_FUNCTION:
        return read_known_function(call, &property->known_function, datum);
    case SXML_SYSTEM_PROPERTY_VALUE_OPTIONAL_FEATURE: {
        const sxml_evaluation_environment *environment =
            sxml_processor_get_evaluation_environment(call->dynamic_context);
        datum->datum_details.boolean =
            environment != NULL &&
            sxml_processor_find_optional_feature(environment->processor,
                                                 property->optional_feature_kind) != NULL;
        break;
    }
    case SXML_SYSTEM_PROPERTY_VALUE_PRODUCT_VERSION:
        datum->datum_details.string.utf8 = sxml_byte_view_from_c_string(sxml_version_text());
        datum->datum_details.string.codepoint_count = datum->datum_details.string.utf8.byte_count;
        datum->datum_details.string.is_ascii = true;
        break;
    }
    return SXML_STATUS_OK;
}
