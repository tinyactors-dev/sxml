/*
 * The system properties (src/system_property_internal.h, D163): one table
 * for fn:system-properties (F&O 4.0, 17.1.9) and the XSLT fn:system-property
 * (XSLT 4.0, 24.2.1). sxml's XPath and XQuery are schema-aware and read
 * typed data (D174), XSLT not yet; fn:doc and fn:parse-xml process
 * XInclude (src/xinclude_internal.h, packet 2.27) and sxml streams XSLT's
 * streamable constructs (D219). Dynamic XSLT, the EXPath modules, DTD
 * validation and invisible XML are optional features (D189, D211, D215). XSLT has
 * backwards-compatible behaviour (packet 7.4).
 *
 * Golden file: src/function_library_json.c (the table it held).
 */
#include "system_property_internal.h"

#include "evaluator_internal.h"
#include "function_library_internal.h"
#include "processor_internal.h"
#include "sxml/version.h"

#define SXML_TEXT_PROPERTY(function_text, xslt_text, value_text)                         \
    {.function_name = SXML_BYTE_VIEW_INITIALIZER(function_text),                          \
     .xslt_name = SXML_BYTE_VIEW_INITIALIZER(xslt_text),                                  \
     .value_kind = SXML_SYSTEM_PROPERTY_VALUE_GIVEN,                                      \
     .value = {.datum_kind = SXML_DATUM_KIND_STRING,                                      \
               .datum_details = {.string = {.utf8 = SXML_BYTE_VIEW_INITIALIZER(value_text), \
                                            .codepoint_count = sizeof(value_text) - 1,    \
                                            .is_ascii = true}}},                          \
     .value_type = SXML_TYPE_XS_STRING}

#define SXML_DECIMAL_PROPERTY(function_text, xslt_text, value_text)                  \
    {.function_name = SXML_BYTE_VIEW_INITIALIZER(function_text),                      \
     .xslt_name = SXML_BYTE_VIEW_INITIALIZER(xslt_text),                              \
     .value_kind = SXML_SYSTEM_PROPERTY_VALUE_GIVEN,                                  \
     .value = {.datum_kind = SXML_DATUM_KIND_DECIMAL,                                 \
               .datum_details = {.decimal_text = SXML_BYTE_VIEW_INITIALIZER(value_text)}}, \
     .value_type = SXML_TYPE_XS_DECIMAL}

#define SXML_BOOLEAN_PROPERTY(function_text, xslt_text, truth)                           \
    {.function_name = SXML_BYTE_VIEW_INITIALIZER(function_text),                          \
     .xslt_name = SXML_BYTE_VIEW_INITIALIZER(xslt_text),                                  \
     .value_kind = SXML_SYSTEM_PROPERTY_VALUE_GIVEN,                                      \
     .value = {.datum_kind = SXML_DATUM_KIND_BOOLEAN, .datum_details = {.boolean = (truth)}}, \
     .value_type = SXML_TYPE_XS_BOOLEAN}

/* An F&O property that is true when a function is known where it is
   asked. */
#define SXML_KNOWN_FUNCTION_PROPERTY(function_text, xslt_text, namespace_value, local_text, arity_value) \
    {.function_name = SXML_BYTE_VIEW_INITIALIZER(function_text),                          \
     .xslt_name = SXML_BYTE_VIEW_INITIALIZER(xslt_text),                                         \
     .value_kind = SXML_SYSTEM_PROPERTY_VALUE_KNOWN_FUNCTION,                             \
     .value = {.datum_kind = SXML_DATUM_KIND_BOOLEAN},                                    \
     .value_type = SXML_TYPE_XS_BOOLEAN,                                                  \
     .known_function = {.function_namespace = (namespace_value),                          \
                        .local_name = SXML_BYTE_VIEW_INITIALIZER(local_text),             \
                        .arity = (arity_value)}}

/* An F&O property that is true when the processor where it is asked names
   an optional feature. */
#define SXML_OPTIONAL_FEATURE_PROPERTY(function_text, feature_kind_value)                \
    {.function_name = SXML_BYTE_VIEW_INITIALIZER(function_text),                          \
     .xslt_name = SXML_BYTE_VIEW_INITIALIZER(""),                                         \
     .value_kind = SXML_SYSTEM_PROPERTY_VALUE_OPTIONAL_FEATURE,                           \
     .value = {.datum_kind = SXML_DATUM_KIND_BOOLEAN},                                    \
     .value_type = SXML_TYPE_XS_BOOLEAN,                                                  \
     .optional_feature_kind = (feature_kind_value)}

static const sxml_system_property sxml_system_property_table[] = {
    SXML_DECIMAL_PROPERTY("xpath-version", "xpath-version", "4.0"),
    SXML_DECIMAL_PROPERTY("xsd-version", "xsd-version", "1.1"),
    SXML_TEXT_PROPERTY("product-name", "product-name", "sxml"),
    {.function_name = SXML_BYTE_VIEW_INITIALIZER("product-version"),
     .xslt_name = SXML_BYTE_VIEW_INITIALIZER("product-version"),
     .value_kind = SXML_SYSTEM_PROPERTY_VALUE_PRODUCT_VERSION,
     .value = {.datum_kind = SXML_DATUM_KIND_STRING},
     .value_type = SXML_TYPE_XS_STRING},
    /* XSLT only (24.2.1). */
    SXML_DECIMAL_PROPERTY("", "version", "4.0"),
    SXML_TEXT_PROPERTY("", "vendor", "sxml"),
    SXML_TEXT_PROPERTY("", "vendor-url", ""),
    /* XQuery, XPath (D174) and XSLT (D179) are schema-aware. */
    SXML_BOOLEAN_PROPERTY("schema-aware", "", true),
    SXML_BOOLEAN_PROPERTY("", "is-schema-aware", true),
    SXML_BOOLEAN_PROPERTY("", "supports-serialization", true),
    /* XSLT 1.0 behaviour (3.8.1; packet 7.4, D197). */
    SXML_BOOLEAN_PROPERTY("", "supports-backwards-compatibility", true),
    SXML_BOOLEAN_PROPERTY("", "supports-namespace-axis", true),
    /* Streaming (18, 19; packets 7.6a and 7.6b, D212, D219). */
    SXML_BOOLEAN_PROPERTY("", "supports-streaming", true),
    SXML_BOOLEAN_PROPERTY("", "supports-dynamic-evaluation", true),
    SXML_BOOLEAN_PROPERTY("", "supports-higher-order-functions", true),
    /* F&O only (17.1.9). */
    SXML_BOOLEAN_PROPERTY("accepts-typed-data", "", true),
    /* The xinclude option of fn:doc and fn:parse-xml (packet 2.27). */
    SXML_BOOLEAN_PROPERTY("supports-xinclude", "", true),
    /* fn:doc and fn:parse-xml validate with dtd-validation true, and the
       tree has is-id and is-idrefs from the DTD (packets 7.14b, 7.14c;
       D199, D210), when the processor names the optional feature
       sxml_dtd_validation_feature (D211). */
    SXML_OPTIONAL_FEATURE_PROPERTY("supports-dtd-validation",
                                   SXML_OPTIONAL_FEATURE_KIND_DTD_VALIDATION),
    SXML_OPTIONAL_FEATURE_PROPERTY("supports-dtd-attribute-typing",
                                   SXML_OPTIONAL_FEATURE_KIND_DTD_VALIDATION),
    /* fn:invisible-xml, when the processor names the optional feature
       sxml_invisible_xml_feature (packet 7.18, D215). */
    SXML_OPTIONAL_FEATURE_PROPERTY("supports-invisible-xml",
                                   SXML_OPTIONAL_FEATURE_KIND_INVISIBLE_XML),
    SXML_KNOWN_FUNCTION_PROPERTY("supports-dynamic-xquery", "", SXML_NAMESPACE_FUNCTIONS,
                                 "load-xquery-module", 1),
    /* The optional feature sxml_xslt_transform_feature (D203). */
    SXML_KNOWN_FUNCTION_PROPERTY("supports-dynamic-xslt", "", SXML_NAMESPACE_FUNCTIONS, "transform",
                                 1),
    /* The optional feature sxml_expath_binary_feature (D198). */
    SXML_KNOWN_FUNCTION_PROPERTY("supports-binary-library", "supports-binary-library",
                                 SXML_NAMESPACE_EXPATH_BINARY, "hex", 1),
    /* The optional feature sxml_expath_file_feature (D200). */
    SXML_KNOWN_FUNCTION_PROPERTY("supports-file-library", "supports-file-library",
                                 SXML_NAMESPACE_EXPATH_FILE, "exists", 1),
    /* sxml does not implement the decimal arithmetic mode (F&O 4.0, 17.1.9). */
    SXML_BOOLEAN_PROPERTY("supports-arithmetic-mode-decimal", "supports-arithmetic-mode-decimal",
                          false),
};

sxml_system_property_view sxml_system_properties(void) {
    return (sxml_system_property_view){
        .properties = sxml_system_property_table,
        .property_count = sizeof(sxml_system_property_table) / sizeof(sxml_system_property_table[0])};
}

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
