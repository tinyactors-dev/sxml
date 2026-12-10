/*
 * The built-in record types (glossary `builtin_record_type`, D133): the
 * nominative record types of F&O 4.0, appendix C "Built-in nominal record
 * types", which "are available in the static context of every
 * application". The function library declares them in the type registry of
 * its item heap when it is initialized, so a sequence type of any
 * expression, and the type text of any row, can name them
 * (`$r instance of fn:dateTime-record`), and the bodies that return such a
 * record annotate it with sxml_function_library_make_record.
 *
 * Golden file: src/function_library.c (comments, status handling).
 *
 * All 16 record types are registered structurally through
 * sxml_type_registry_register_item_type without invoking the XPath parser
 * during processor initialization. All names are declared before any fields
 * are defined so recursive references (such as
 * fn:random-number-generator-record and fn:schema-type-record) resolve
 * directly to their declared identifiers.
 *
 * This file is not a library part: it defines no row view.
 */
#include "function_library_internal.h"
#include "sxml/name.h"
#include "sxml/types.h"
#include "sxml/xdm.h"

#include <stddef.h>

typedef enum builtin_record_slot {
    SXML_RECORD_ARRAY_SORT_KEY = 0,
    SXML_RECORD_ATTRIBUTE_CONVERSION_PLAN,
    SXML_RECORD_CAPTURED_GROUP,
    SXML_RECORD_COMPILED_REGEX,
    SXML_RECORD_DATE_TIME,
    SXML_RECORD_DIVISION,
    SXML_RECORD_ELEMENT_CONVERSION_PLAN,
    SXML_RECORD_LOAD_XQUERY_MODULE,
    SXML_RECORD_LOCATION,
    SXML_RECORD_MATCHING_SEGMENT,
    SXML_RECORD_PARSED_CSV_STRUCTURE,
    SXML_RECORD_RANDOM_NUMBER_GENERATOR,
    SXML_RECORD_SCHEMA_TYPE,
    SXML_RECORD_SORT_KEY,
    SXML_RECORD_URI_STRUCTURE,
    SXML_RECORD_VALIDATION_RESULT,
    SXML_BUILTIN_RECORD_COUNT,
} builtin_record_slot;

static const sxml_byte_view builtin_record_names[SXML_BUILTIN_RECORD_COUNT] = {
    [SXML_RECORD_ARRAY_SORT_KEY] = SXML_BYTE_VIEW_INITIALIZER("array-sort-key-record"),
    [SXML_RECORD_ATTRIBUTE_CONVERSION_PLAN] =
        SXML_BYTE_VIEW_INITIALIZER("attribute-conversion-plan-record"),
    [SXML_RECORD_CAPTURED_GROUP] = SXML_BYTE_VIEW_INITIALIZER("captured-group-record"),
    [SXML_RECORD_COMPILED_REGEX] = SXML_BYTE_VIEW_INITIALIZER("compiled-regex-record"),
    [SXML_RECORD_DATE_TIME] = SXML_BYTE_VIEW_INITIALIZER("dateTime-record"),
    [SXML_RECORD_DIVISION] = SXML_BYTE_VIEW_INITIALIZER("division-record"),
    [SXML_RECORD_ELEMENT_CONVERSION_PLAN] =
        SXML_BYTE_VIEW_INITIALIZER("element-conversion-plan-record"),
    [SXML_RECORD_LOAD_XQUERY_MODULE] = SXML_BYTE_VIEW_INITIALIZER("load-xquery-module-record"),
    [SXML_RECORD_LOCATION] = SXML_BYTE_VIEW_INITIALIZER("location-record"),
    [SXML_RECORD_MATCHING_SEGMENT] = SXML_BYTE_VIEW_INITIALIZER("matching-segment-record"),
    [SXML_RECORD_PARSED_CSV_STRUCTURE] =
        SXML_BYTE_VIEW_INITIALIZER("parsed-csv-structure-record"),
    [SXML_RECORD_RANDOM_NUMBER_GENERATOR] =
        SXML_BYTE_VIEW_INITIALIZER("random-number-generator-record"),
    [SXML_RECORD_SCHEMA_TYPE] = SXML_BYTE_VIEW_INITIALIZER("schema-type-record"),
    [SXML_RECORD_SORT_KEY] = SXML_BYTE_VIEW_INITIALIZER("sort-key-record"),
    [SXML_RECORD_URI_STRUCTURE] = SXML_BYTE_VIEW_INITIALIZER("uri-structure-record"),
    [SXML_RECORD_VALIDATION_RESULT] = SXML_BYTE_VIEW_INITIALIZER("validation-result-record"),
};

typedef struct record_builder {
    sxml_type_registry *registry;
    sxml_name_pool *name_pool;
    sxml_type_identifier declared[SXML_BUILTIN_RECORD_COUNT];
    sxml_type_identifier resolved[SXML_BUILTIN_RECORD_COUNT];
    /* Shared constituent types built once when needed. */
    sxml_type_identifier order_enumeration;
    sxml_type_identifier integer_or_string;
} record_builder;

static sxml_sequence_type sequence_of(sxml_type_identifier item_type,
                                      sxml_occurrence occurrence) {
    return (sxml_sequence_type){.item_type = item_type, .occurrence = occurrence};
}

static sxml_sequence_type builtin_sequence(sxml_builtin_type builtin_type,
                                           sxml_occurrence occurrence) {
    return sequence_of(sxml_builtin_type_identifier(builtin_type), occurrence);
}

static sxml_status intern_fn_name(sxml_name_pool *name_pool, sxml_byte_view local_name,
                                  sxml_name_identifier *name) {
    return sxml_name_pool_intern_name(
        name_pool,
        &(sxml_name_request){
            .namespace_uri = sxml_well_known_namespace_identifier(SXML_NAMESPACE_FUNCTIONS),
            .local_name = local_name},
        name);
}

static sxml_status register_enumeration(sxml_type_registry *registry,
                                        sxml_byte_view_list values,
                                        sxml_type_identifier *item_type) {
    return sxml_type_registry_register_item_type(
        registry,
        &(sxml_type_description){.variety = SXML_TYPE_VARIETY_ENUMERATION,
                                 .variety_details = {.enumeration_values = values}},
        item_type);
}

static sxml_status register_choice(sxml_type_registry *registry,
                                   sxml_type_identifier_view members,
                                   sxml_type_identifier *item_type) {
    return sxml_type_registry_register_item_type(
        registry,
        &(sxml_type_description){.variety = SXML_TYPE_VARIETY_CHOICE,
                                 .variety_details = {.member_types = members}},
        item_type);
}

static sxml_status register_map_type(sxml_type_registry *registry, sxml_map_type map_type,
                                     sxml_type_identifier *item_type) {
    return sxml_type_registry_register_item_type(
        registry,
        &(sxml_type_description){.variety = SXML_TYPE_VARIETY_MAP,
                                 .variety_details = {.map_type = map_type}},
        item_type);
}

static sxml_status register_array_type(sxml_type_registry *registry, sxml_array_type array_type,
                                       sxml_type_identifier *item_type) {
    return sxml_type_registry_register_item_type(
        registry,
        &(sxml_type_description){.variety = SXML_TYPE_VARIETY_ARRAY,
                                 .variety_details = {.array_type = array_type}},
        item_type);
}

static sxml_status register_function_type(sxml_type_registry *registry,
                                          sxml_function_type function_type,
                                          sxml_type_identifier *item_type) {
    return sxml_type_registry_register_item_type(
        registry,
        &(sxml_type_description){.variety = SXML_TYPE_VARIETY_FUNCTION,
                                 .variety_details = {.function_type = function_type}},
        item_type);
}

static sxml_status ensure_order_enumeration(record_builder *builder,
                                            sxml_type_identifier *item_type) {
    if (builder->order_enumeration.index == SXML_TYPE_NONE) {
        static const sxml_byte_view values[] = {
            SXML_BYTE_VIEW_INITIALIZER("ascending"),
            SXML_BYTE_VIEW_INITIALIZER("descending"),
        };
        const sxml_status status = register_enumeration(
            builder->registry,
            (sxml_byte_view_list){.byte_views = values,
                                  .byte_view_count = sizeof(values) / sizeof(values[0])},
            &builder->order_enumeration);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    *item_type = builder->order_enumeration;
    return SXML_STATUS_OK;
}

static sxml_status ensure_integer_or_string(record_builder *builder,
                                            sxml_type_identifier *item_type) {
    if (builder->integer_or_string.index == SXML_TYPE_NONE) {
        const sxml_type_identifier members[] = {
            sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
            sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
        };
        const sxml_status status = register_choice(
            builder->registry,
            (sxml_type_identifier_view){.type_identifiers = members, .type_identifier_count = 2},
            &builder->integer_or_string);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    *item_type = builder->integer_or_string;
    return SXML_STATUS_OK;
}

static sxml_status define_fields(sxml_type_registry *registry, sxml_type_identifier record_type,
                                 sxml_record_field_view fields) {
    return sxml_type_registry_define_record_fields(
        registry, &(sxml_record_definition){.record_type = record_type, .record_fields = fields});
}

#define SXML_FIELD(name_literal, sequence_type)                                                \
    {.field_name = SXML_BYTE_VIEW_INITIALIZER(name_literal), .field_type = (sequence_type)}

#define SXML_DEFINE_FIELDS(registry_pointer, target_type, field_array)                         \
    define_fields((registry_pointer), (target_type),                                           \
                  (sxml_record_field_view){                                                    \
                      .record_fields = (field_array),                                          \
                      .record_field_count = sizeof(field_array) / sizeof((field_array)[0])})

/* 15.2.27: array-sort-key-record */
static sxml_status define_array_sort_key_record(record_builder *builder,
                                                sxml_type_identifier record_type) {
    const sxml_sequence_type key_parameters[] = {
        builtin_sequence(SXML_TYPE_ITEM, SXML_OCCURRENCE_ZERO_OR_MORE),
    };
    sxml_type_identifier key_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier order_type = {.index = SXML_TYPE_NONE};
    sxml_status status = register_function_type(
        builder->registry,
        (sxml_function_type){
            .is_any_function = false,
            .parameter_types = {.sequence_types = key_parameters, .sequence_type_count = 1},
            .result_type =
                builtin_sequence(SXML_TYPE_XS_ANY_ATOMIC_TYPE, SXML_OCCURRENCE_ZERO_OR_MORE)},
        &key_function);
    if (status == SXML_STATUS_OK) {
        status = ensure_order_enumeration(builder, &order_type);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_record_field fields[] = {
        SXML_FIELD("key", sequence_of(key_function, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("collation", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("order", sequence_of(order_type, SXML_OCCURRENCE_ZERO_OR_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 14.6.5.2: attribute-conversion-plan-record */
static sxml_status define_attribute_conversion_plan_record(record_builder *builder,
                                                           sxml_type_identifier record_type) {
    static const sxml_byte_view values[] = {
        SXML_BYTE_VIEW_INITIALIZER("integer"), SXML_BYTE_VIEW_INITIALIZER("decimal"),
        SXML_BYTE_VIEW_INITIALIZER("double"),  SXML_BYTE_VIEW_INITIALIZER("boolean"),
        SXML_BYTE_VIEW_INITIALIZER("string"),  SXML_BYTE_VIEW_INITIALIZER("skip"),
    };
    sxml_type_identifier kind_type = {.index = SXML_TYPE_NONE};
    const sxml_status status = register_enumeration(
        builder->registry,
        (sxml_byte_view_list){.byte_views = values,
                              .byte_view_count = sizeof(values) / sizeof(values[0])},
        &kind_type);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_record_field fields[] = {
        SXML_FIELD("type", sequence_of(kind_type, SXML_OCCURRENCE_ZERO_OR_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 6.3.7: captured-group-record */
static sxml_status define_captured_group_record(record_builder *builder,
                                                sxml_type_identifier record_type) {
    const sxml_record_field fields[] = {
        SXML_FIELD("value", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("position",
                   builtin_sequence(SXML_TYPE_XS_INTEGER, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("nr", builtin_sequence(SXML_TYPE_XS_INTEGER, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("name", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 6.3.9: compiled-regex-record */
static sxml_status define_compiled_regex_record(record_builder *builder,
                                                sxml_type_identifier record_type) {
    const sxml_sequence_type single_string[] = {
        builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_EXACTLY_ONE),
    };
    sxml_type_identifier matches_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier tokenize_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier key_choice = {.index = SXML_TYPE_NONE};
    sxml_type_identifier group_map = {.index = SXML_TYPE_NONE};
    sxml_type_identifier callback_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier replacement_choice = {.index = SXML_TYPE_NONE};
    sxml_type_identifier replace_function = {.index = SXML_TYPE_NONE};
    sxml_name_identifier analyze_element_name = {.index = 0};
    sxml_type_identifier analyze_element = {.index = SXML_TYPE_NONE};
    sxml_type_identifier analyze_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier segments_function = {.index = SXML_TYPE_NONE};

    sxml_status status = register_function_type(
        builder->registry,
        (sxml_function_type){
            .is_any_function = false,
            .parameter_types = {.sequence_types = single_string, .sequence_type_count = 1},
            .result_type = builtin_sequence(SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_EXACTLY_ONE)},
        &matches_function);
    if (status == SXML_STATUS_OK) {
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = single_string, .sequence_type_count = 1},
                .result_type =
                    builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_MORE)},
            &tokenize_function);
    }
    if (status == SXML_STATUS_OK) {
        status = ensure_integer_or_string(builder, &key_choice);
    }
    if (status == SXML_STATUS_OK) {
        status = register_map_type(
            builder->registry,
            (sxml_map_type){
                .is_any_map = false,
                .key_type = key_choice,
                .value_type =
                    builtin_sequence(SXML_TYPE_XS_UNTYPED_ATOMIC, SXML_OCCURRENCE_EXACTLY_ONE)},
            &group_map);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_sequence_type callback_parameters[] = {
            builtin_sequence(SXML_TYPE_XS_UNTYPED_ATOMIC, SXML_OCCURRENCE_EXACTLY_ONE),
            sequence_of(group_map, SXML_OCCURRENCE_EXACTLY_ONE),
        };
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = callback_parameters,
                                    .sequence_type_count = 2},
                .result_type = builtin_sequence(SXML_TYPE_ITEM, SXML_OCCURRENCE_ZERO_OR_ONE)},
            &callback_function);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_type_identifier members[] = {
            sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
            callback_function,
        };
        status = register_choice(
            builder->registry,
            (sxml_type_identifier_view){.type_identifiers = members, .type_identifier_count = 2},
            &replacement_choice);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_sequence_type replace_parameters[] = {
            builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_EXACTLY_ONE),
            sequence_of(replacement_choice, SXML_OCCURRENCE_ZERO_OR_ONE),
        };
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = replace_parameters,
                                    .sequence_type_count = 2},
                .result_type = builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_EXACTLY_ONE)},
            &replace_function);
    }
    if (status == SXML_STATUS_OK) {
        status = intern_fn_name(builder->name_pool,
                                SXML_BYTE_VIEW_FROM_LITERAL("analyze-string-result"),
                                &analyze_element_name);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_type_registry_register_item_type(
            builder->registry,
            &(sxml_type_description){
                .variety = SXML_TYPE_VARIETY_NODE_TEST,
                .variety_details =
                    {.node_test = {.node_kind = SXML_NODE_KIND_ELEMENT,
                                   .name_test = {.name_test_kind =
                                                     SXML_NAME_TEST_KIND_EXPANDED_NAME,
                                                 .expanded_name = analyze_element_name}}}},
            &analyze_element);
    }
    if (status == SXML_STATUS_OK) {
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = single_string, .sequence_type_count = 1},
                .result_type = sequence_of(analyze_element, SXML_OCCURRENCE_EXACTLY_ONE)},
            &analyze_function);
    }
    if (status == SXML_STATUS_OK) {
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = single_string, .sequence_type_count = 1},
                .result_type = sequence_of(builder->resolved[SXML_RECORD_MATCHING_SEGMENT],
                                           SXML_OCCURRENCE_ZERO_OR_MORE)},
            &segments_function);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_record_field fields[] = {
        SXML_FIELD("pattern", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("flags", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("matches", sequence_of(matches_function, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("tokenize", sequence_of(tokenize_function, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("replace", sequence_of(replace_function, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("analyze-string", sequence_of(analyze_function, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("matching-segments",
                   sequence_of(segments_function, SXML_OCCURRENCE_EXACTLY_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 9.3: dateTime-record */
static sxml_status define_date_time_record(record_builder *builder,
                                           sxml_type_identifier record_type) {
    const sxml_record_field fields[] = {
        SXML_FIELD("year", builtin_sequence(SXML_TYPE_XS_INTEGER, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("month", builtin_sequence(SXML_TYPE_XS_INTEGER, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("day", builtin_sequence(SXML_TYPE_XS_INTEGER, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("hours", builtin_sequence(SXML_TYPE_XS_INTEGER, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("minutes", builtin_sequence(SXML_TYPE_XS_INTEGER, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("seconds", builtin_sequence(SXML_TYPE_XS_DECIMAL, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("timezone",
                   builtin_sequence(SXML_TYPE_XS_DAY_TIME_DURATION, SXML_OCCURRENCE_ZERO_OR_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 4.3.2: division-record */
static sxml_status define_division_record(record_builder *builder,
                                          sxml_type_identifier record_type) {
    const sxml_record_field fields[] = {
        SXML_FIELD("quotient",
                   builtin_sequence(SXML_TYPE_XS_DECIMAL, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("remainder",
                   builtin_sequence(SXML_TYPE_XS_DECIMAL, SXML_OCCURRENCE_EXACTLY_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 14.6.5.1: element-conversion-plan-record */
static sxml_status define_element_conversion_plan_record(record_builder *builder,
                                                         sxml_type_identifier record_type) {
    static const sxml_byte_view layout_values[] = {
        SXML_BYTE_VIEW_INITIALIZER("empty"),      SXML_BYTE_VIEW_INITIALIZER("empty-plus"),
        SXML_BYTE_VIEW_INITIALIZER("simple"),     SXML_BYTE_VIEW_INITIALIZER("simple-plus"),
        SXML_BYTE_VIEW_INITIALIZER("list"),       SXML_BYTE_VIEW_INITIALIZER("list-plus"),
        SXML_BYTE_VIEW_INITIALIZER("record"),     SXML_BYTE_VIEW_INITIALIZER("sequence"),
        SXML_BYTE_VIEW_INITIALIZER("mixed"),      SXML_BYTE_VIEW_INITIALIZER("xml"),
        SXML_BYTE_VIEW_INITIALIZER("error"),      SXML_BYTE_VIEW_INITIALIZER("deep-skip"),
    };
    static const sxml_byte_view kind_values[] = {
        SXML_BYTE_VIEW_INITIALIZER("integer"), SXML_BYTE_VIEW_INITIALIZER("decimal"),
        SXML_BYTE_VIEW_INITIALIZER("double"),  SXML_BYTE_VIEW_INITIALIZER("boolean"),
        SXML_BYTE_VIEW_INITIALIZER("string"),
    };
    sxml_type_identifier layout_type = {.index = SXML_TYPE_NONE};
    sxml_type_identifier kind_type = {.index = SXML_TYPE_NONE};
    sxml_status status = register_enumeration(
        builder->registry,
        (sxml_byte_view_list){.byte_views = layout_values,
                              .byte_view_count = sizeof(layout_values) / sizeof(layout_values[0])},
        &layout_type);
    if (status == SXML_STATUS_OK) {
        status = register_enumeration(
            builder->registry,
            (sxml_byte_view_list){.byte_views = kind_values,
                                  .byte_view_count = sizeof(kind_values) / sizeof(kind_values[0])},
            &kind_type);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_record_field fields[] = {
        SXML_FIELD("layout", sequence_of(layout_type, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("child", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("type", sequence_of(kind_type, SXML_OCCURRENCE_ZERO_OR_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 18.1: load-xquery-module-record */
static sxml_status define_load_xquery_module_record(record_builder *builder,
                                                    sxml_type_identifier record_type) {
    sxml_type_identifier variables_map = {.index = SXML_TYPE_NONE};
    sxml_type_identifier arity_map = {.index = SXML_TYPE_NONE};
    sxml_type_identifier functions_map = {.index = SXML_TYPE_NONE};
    sxml_status status = register_map_type(
        builder->registry,
        (sxml_map_type){.is_any_map = false,
                        .key_type = sxml_builtin_type_identifier(SXML_TYPE_XS_QNAME),
                        .value_type = builtin_sequence(SXML_TYPE_ITEM, SXML_OCCURRENCE_ZERO_OR_MORE)},
        &variables_map);
    if (status == SXML_STATUS_OK) {
        status = register_map_type(
            builder->registry,
            (sxml_map_type){
                .is_any_map = false,
                .key_type = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER),
                .value_type = builtin_sequence(SXML_TYPE_FUNCTION, SXML_OCCURRENCE_EXACTLY_ONE)},
            &arity_map);
    }
    if (status == SXML_STATUS_OK) {
        status = register_map_type(
            builder->registry,
            (sxml_map_type){.is_any_map = false,
                            .key_type = sxml_builtin_type_identifier(SXML_TYPE_XS_QNAME),
                            .value_type = sequence_of(arity_map, SXML_OCCURRENCE_EXACTLY_ONE)},
            &functions_map);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_record_field fields[] = {
        SXML_FIELD("variables", sequence_of(variables_map, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("functions", sequence_of(functions_map, SXML_OCCURRENCE_EXACTLY_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 12.1.8: location-record */
static sxml_status define_location_record(record_builder *builder,
                                          sxml_type_identifier record_type) {
    const sxml_record_field fields[] = {
        SXML_FIELD("system-id",
                   builtin_sequence(SXML_TYPE_XS_ANY_URI, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("public-id", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("line-number",
                   builtin_sequence(SXML_TYPE_XS_POSITIVE_INTEGER, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("column-number",
                   builtin_sequence(SXML_TYPE_XS_POSITIVE_INTEGER, SXML_OCCURRENCE_ZERO_OR_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 6.3.6: matching-segment-record */
static sxml_status define_matching_segment_record(record_builder *builder,
                                                  sxml_type_identifier record_type) {
    sxml_type_identifier key_choice = {.index = SXML_TYPE_NONE};
    sxml_type_identifier groups_map = {.index = SXML_TYPE_NONE};
    sxml_status status = ensure_integer_or_string(builder, &key_choice);
    if (status == SXML_STATUS_OK) {
        status = register_map_type(
            builder->registry,
            (sxml_map_type){.is_any_map = false,
                            .key_type = key_choice,
                            .value_type =
                                sequence_of(builder->resolved[SXML_RECORD_CAPTURED_GROUP],
                                            SXML_OCCURRENCE_EXACTLY_ONE)},
            &groups_map);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_record_field fields[] = {
        SXML_FIELD("substring", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("position",
                   builtin_sequence(SXML_TYPE_XS_INTEGER, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("groups", sequence_of(groups_map, SXML_OCCURRENCE_EXACTLY_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 17.5.6: parsed-csv-structure-record */
static sxml_status define_parsed_csv_structure_record(record_builder *builder,
                                                      sxml_type_identifier record_type) {
    sxml_type_identifier column_index_map = {.index = SXML_TYPE_NONE};
    sxml_type_identifier row_array = {.index = SXML_TYPE_NONE};
    sxml_type_identifier column_selector = {.index = SXML_TYPE_NONE};
    sxml_type_identifier get_function = {.index = SXML_TYPE_NONE};
    sxml_status status = register_map_type(
        builder->registry,
        (sxml_map_type){
            .is_any_map = false,
            .key_type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
            .value_type = builtin_sequence(SXML_TYPE_XS_INTEGER, SXML_OCCURRENCE_EXACTLY_ONE)},
        &column_index_map);
    if (status == SXML_STATUS_OK) {
        status = register_array_type(
            builder->registry,
            (sxml_array_type){
                .is_any_array = false,
                .member_type = builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_EXACTLY_ONE)},
            &row_array);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_type_identifier members[] = {
            sxml_builtin_type_identifier(SXML_TYPE_XS_POSITIVE_INTEGER),
            sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
        };
        status = register_choice(
            builder->registry,
            (sxml_type_identifier_view){.type_identifiers = members, .type_identifier_count = 2},
            &column_selector);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_sequence_type get_parameters[] = {
            builtin_sequence(SXML_TYPE_XS_POSITIVE_INTEGER, SXML_OCCURRENCE_EXACTLY_ONE),
            sequence_of(column_selector, SXML_OCCURRENCE_EXACTLY_ONE),
        };
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = get_parameters, .sequence_type_count = 2},
                .result_type = builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_EXACTLY_ONE)},
            &get_function);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_record_field fields[] = {
        SXML_FIELD("columns", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_MORE)),
        SXML_FIELD("column-index", sequence_of(column_index_map, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("rows", sequence_of(row_array, SXML_OCCURRENCE_ZERO_OR_MORE)),
        SXML_FIELD("get", sequence_of(get_function, SXML_OCCURRENCE_EXACTLY_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 4.11.1: random-number-generator-record */
static sxml_status define_random_number_generator_record(record_builder *builder,
                                                         sxml_type_identifier record_type) {
    sxml_type_identifier next_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier permute_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier take_function = {.index = SXML_TYPE_NONE};
    sxml_status status = register_function_type(
        builder->registry,
        (sxml_function_type){
            .is_any_function = false,
            .parameter_types = {.sequence_types = NULL, .sequence_type_count = 0},
            .result_type = sequence_of(builder->resolved[SXML_RECORD_RANDOM_NUMBER_GENERATOR],
                                       SXML_OCCURRENCE_EXACTLY_ONE)},
        &next_function);
    if (status == SXML_STATUS_OK) {
        const sxml_sequence_type permute_parameters[] = {
            builtin_sequence(SXML_TYPE_ITEM, SXML_OCCURRENCE_ZERO_OR_MORE),
        };
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = permute_parameters, .sequence_type_count = 1},
                .result_type = builtin_sequence(SXML_TYPE_ITEM, SXML_OCCURRENCE_ZERO_OR_MORE)},
            &permute_function);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_sequence_type take_parameters[] = {
            builtin_sequence(SXML_TYPE_XS_NON_NEGATIVE_INTEGER, SXML_OCCURRENCE_EXACTLY_ONE),
        };
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = take_parameters, .sequence_type_count = 1},
                .result_type =
                    builtin_sequence(SXML_TYPE_XS_DOUBLE, SXML_OCCURRENCE_ZERO_OR_MORE)},
            &take_function);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_record_field fields[] = {
        SXML_FIELD("number", builtin_sequence(SXML_TYPE_XS_DOUBLE, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("next", sequence_of(next_function, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("permute", sequence_of(permute_function, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("take", sequence_of(take_function, SXML_OCCURRENCE_EXACTLY_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 19.1.1: schema-type-record */
static sxml_status define_schema_type_record(record_builder *builder,
                                             sxml_type_identifier record_type) {
    static const sxml_byte_view variety_values[] = {
        SXML_BYTE_VIEW_INITIALIZER("atomic"),       SXML_BYTE_VIEW_INITIALIZER("list"),
        SXML_BYTE_VIEW_INITIALIZER("union"),        SXML_BYTE_VIEW_INITIALIZER("empty"),
        SXML_BYTE_VIEW_INITIALIZER("simple"),       SXML_BYTE_VIEW_INITIALIZER("element-only"),
        SXML_BYTE_VIEW_INITIALIZER("mixed"),
    };
    const sxml_type_identifier self_type = builder->resolved[SXML_RECORD_SCHEMA_TYPE];
    sxml_type_identifier optional_self_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier exact_self_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier many_self_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier variety_type = {.index = SXML_TYPE_NONE};
    sxml_type_identifier matches_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier constructor_function = {.index = SXML_TYPE_NONE};

    sxml_status status = register_function_type(
        builder->registry,
        (sxml_function_type){.is_any_function = false,
                             .parameter_types = {.sequence_types = NULL, .sequence_type_count = 0},
                             .result_type = sequence_of(self_type, SXML_OCCURRENCE_ZERO_OR_ONE)},
        &optional_self_function);
    if (status == SXML_STATUS_OK) {
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = NULL, .sequence_type_count = 0},
                .result_type = sequence_of(self_type, SXML_OCCURRENCE_EXACTLY_ONE)},
            &exact_self_function);
    }
    if (status == SXML_STATUS_OK) {
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = NULL, .sequence_type_count = 0},
                .result_type = sequence_of(self_type, SXML_OCCURRENCE_ZERO_OR_MORE)},
            &many_self_function);
    }
    if (status == SXML_STATUS_OK) {
        status = register_enumeration(
            builder->registry,
            (sxml_byte_view_list){
                .byte_views = variety_values,
                .byte_view_count = sizeof(variety_values) / sizeof(variety_values[0])},
            &variety_type);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_sequence_type matches_parameters[] = {
            builtin_sequence(SXML_TYPE_XS_ANY_ATOMIC_TYPE, SXML_OCCURRENCE_EXACTLY_ONE),
        };
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = matches_parameters, .sequence_type_count = 1},
                .result_type =
                    builtin_sequence(SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_EXACTLY_ONE)},
            &matches_function);
    }
    if (status == SXML_STATUS_OK) {
        const sxml_sequence_type constructor_parameters[] = {
            builtin_sequence(SXML_TYPE_XS_ANY_ATOMIC_TYPE, SXML_OCCURRENCE_ZERO_OR_ONE),
        };
        status = register_function_type(
            builder->registry,
            (sxml_function_type){
                .is_any_function = false,
                .parameter_types = {.sequence_types = constructor_parameters,
                                    .sequence_type_count = 1},
                .result_type =
                    builtin_sequence(SXML_TYPE_XS_ANY_ATOMIC_TYPE, SXML_OCCURRENCE_ZERO_OR_MORE)},
            &constructor_function);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_record_field fields[] = {
        SXML_FIELD("name", builtin_sequence(SXML_TYPE_XS_QNAME, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("is-simple",
                   builtin_sequence(SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("base-type", sequence_of(optional_self_function, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("primitive-type",
                   sequence_of(exact_self_function, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("variety", sequence_of(variety_type, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("members", sequence_of(many_self_function, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("simple-content-type",
                   sequence_of(exact_self_function, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("matches", sequence_of(matches_function, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("constructor", sequence_of(constructor_function, SXML_OCCURRENCE_ZERO_OR_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 2.5.19: sort-key-record */
static sxml_status define_sort_key_record(record_builder *builder,
                                          sxml_type_identifier record_type) {
    const sxml_sequence_type key_parameters[] = {
        builtin_sequence(SXML_TYPE_ITEM, SXML_OCCURRENCE_EXACTLY_ONE),
    };
    sxml_type_identifier key_function = {.index = SXML_TYPE_NONE};
    sxml_type_identifier order_type = {.index = SXML_TYPE_NONE};
    sxml_status status = register_function_type(
        builder->registry,
        (sxml_function_type){
            .is_any_function = false,
            .parameter_types = {.sequence_types = key_parameters, .sequence_type_count = 1},
            .result_type =
                builtin_sequence(SXML_TYPE_XS_ANY_ATOMIC_TYPE, SXML_OCCURRENCE_ZERO_OR_MORE)},
        &key_function);
    if (status == SXML_STATUS_OK) {
        status = ensure_order_enumeration(builder, &order_type);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_record_field fields[] = {
        SXML_FIELD("key", sequence_of(key_function, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("collation", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("order", sequence_of(order_type, SXML_OCCURRENCE_ZERO_OR_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 7.6.1: uri-structure-record */
static sxml_status define_uri_structure_record(record_builder *builder,
                                               sxml_type_identifier record_type) {
    sxml_type_identifier query_parameters_map = {.index = SXML_TYPE_NONE};
    const sxml_status status = register_map_type(
        builder->registry,
        (sxml_map_type){
            .is_any_map = false,
            .key_type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
            .value_type = builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_MORE)},
        &query_parameters_map);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_record_field fields[] = {
        SXML_FIELD("uri", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("scheme", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("absolute", builtin_sequence(SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("hierarchical",
                   builtin_sequence(SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("authority", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("userinfo", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("host", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("port", builtin_sequence(SXML_TYPE_XS_INTEGER, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("path", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("query", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("fragment", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("path-segments",
                   builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_MORE)),
        SXML_FIELD("query-parameters",
                   sequence_of(query_parameters_map, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("filepath", builtin_sequence(SXML_TYPE_XS_STRING, SXML_OCCURRENCE_ZERO_OR_ONE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

/* 17.2.6: validation-result-record */
static sxml_status define_validation_result_record(record_builder *builder,
                                                   sxml_type_identifier record_type) {
    const sxml_record_field fields[] = {
        SXML_FIELD("is-valid", builtin_sequence(SXML_TYPE_XS_BOOLEAN, SXML_OCCURRENCE_EXACTLY_ONE)),
        SXML_FIELD("typed-node", builtin_sequence(SXML_TYPE_NODE, SXML_OCCURRENCE_ZERO_OR_ONE)),
        SXML_FIELD("error-details", builtin_sequence(SXML_TYPE_MAP, SXML_OCCURRENCE_ZERO_OR_MORE)),
    };
    return SXML_DEFINE_FIELDS(builder->registry, record_type, fields);
}

static sxml_status define_builtin_record(record_builder *builder, builtin_record_slot slot) {
    const sxml_type_identifier record_type = builder->declared[slot];
    switch (slot) {
    case SXML_RECORD_ARRAY_SORT_KEY:
        return define_array_sort_key_record(builder, record_type);
    case SXML_RECORD_ATTRIBUTE_CONVERSION_PLAN:
        return define_attribute_conversion_plan_record(builder, record_type);
    case SXML_RECORD_CAPTURED_GROUP:
        return define_captured_group_record(builder, record_type);
    case SXML_RECORD_COMPILED_REGEX:
        return define_compiled_regex_record(builder, record_type);
    case SXML_RECORD_DATE_TIME:
        return define_date_time_record(builder, record_type);
    case SXML_RECORD_DIVISION:
        return define_division_record(builder, record_type);
    case SXML_RECORD_ELEMENT_CONVERSION_PLAN:
        return define_element_conversion_plan_record(builder, record_type);
    case SXML_RECORD_LOAD_XQUERY_MODULE:
        return define_load_xquery_module_record(builder, record_type);
    case SXML_RECORD_LOCATION:
        return define_location_record(builder, record_type);
    case SXML_RECORD_MATCHING_SEGMENT:
        return define_matching_segment_record(builder, record_type);
    case SXML_RECORD_PARSED_CSV_STRUCTURE:
        return define_parsed_csv_structure_record(builder, record_type);
    case SXML_RECORD_RANDOM_NUMBER_GENERATOR:
        return define_random_number_generator_record(builder, record_type);
    case SXML_RECORD_SCHEMA_TYPE:
        return define_schema_type_record(builder, record_type);
    case SXML_RECORD_SORT_KEY:
        return define_sort_key_record(builder, record_type);
    case SXML_RECORD_URI_STRUCTURE:
        return define_uri_structure_record(builder, record_type);
    case SXML_RECORD_VALIDATION_RESULT:
        return define_validation_result_record(builder, record_type);
    case SXML_BUILTIN_RECORD_COUNT:
        break;
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

sxml_status sxml_function_library_declare_record_types(sxml_function_library *library) {
    sxml_item_heap *item_heap = sxml_function_library_get_item_heap(library);
    record_builder builder = {.registry = sxml_item_heap_get_type_registry(item_heap),
                              .name_pool = sxml_item_heap_get_name_pool(item_heap),
                              .order_enumeration = {.index = SXML_TYPE_NONE},
                              .integer_or_string = {.index = SXML_TYPE_NONE}};
    for (size_t record_index = 0; record_index < SXML_BUILTIN_RECORD_COUNT; record_index += 1) {
        builder.declared[record_index] = (sxml_type_identifier){.index = SXML_TYPE_NONE};
        builder.resolved[record_index] = (sxml_type_identifier){.index = SXML_TYPE_NONE};
    }
    sxml_status status = SXML_STATUS_OK;
    for (size_t record_index = 0;
         status == SXML_STATUS_OK && record_index < SXML_BUILTIN_RECORD_COUNT; record_index += 1) {
        sxml_name_identifier name = {.index = 0};
        sxml_type_identifier known = {.index = SXML_TYPE_NONE};
        status = intern_fn_name(builder.name_pool, builtin_record_names[record_index], &name);
        if (status == SXML_STATUS_OK) {
            if (sxml_type_registry_find_type(builder.registry, name, &known)) {
                builder.resolved[record_index] = known;
            } else {
                status = sxml_type_registry_declare_nominative_record_type(
                    builder.registry, name, &builder.declared[record_index]);
                builder.resolved[record_index] = builder.declared[record_index];
            }
        }
    }
    for (size_t record_index = 0;
         status == SXML_STATUS_OK && record_index < SXML_BUILTIN_RECORD_COUNT; record_index += 1) {
        if (builder.declared[record_index].index != SXML_TYPE_NONE) {
            status = define_builtin_record(&builder, (builtin_record_slot)record_index);
        }
    }
    return status;
}

sxml_status sxml_function_library_find_record_type(sxml_item_heap *item_heap,
                                                   sxml_byte_view local_name,
                                                   sxml_type_identifier *record_type) {
    sxml_name_identifier name = {.index = 0};
    if (!sxml_name_pool_find_name(
            sxml_item_heap_get_name_pool(item_heap),
            &(sxml_name_request){
                .namespace_uri = sxml_well_known_namespace_identifier(SXML_NAMESPACE_FUNCTIONS),
                .local_name = local_name},
            &name) ||
        !sxml_type_registry_find_type(sxml_item_heap_get_type_registry(item_heap), name,
                                      record_type)) {
        /* No function library declared the built-in record types on this
           heap: an error in sxml itself. */
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return SXML_STATUS_OK;
}

sxml_status sxml_function_library_make_record(const sxml_function_call *call,
                                              const sxml_builtin_record_request *request,
                                              sxml_sequence *record) {
    sxml_type_identifier record_type = {.index = SXML_TYPE_NONE};
    sxml_status status =
        sxml_function_library_find_record_type(call->item_heap, request->local_name, &record_type);
    sxml_item made = {.representation = 0};
    if (status == SXML_STATUS_OK) {
        status = sxml_record_make(call->item_heap,
                                  &(sxml_record_request){.record_type = record_type,
                                                         .field_values = request->field_values},
                                  &made);
    }
    if (status == SXML_STATUS_OK) {
        *record = sxml_sequence_from_item(made);
    }
    return status;
}
