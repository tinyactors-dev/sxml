/* Linked into the build-time checker beside SXML's shared property table.
   use-when, shadow attributes, static variable initializers and residual
   queries all see the capabilities of the same closed application profile. */
#include "system_property_internal.h"
#include "sxml/version.h"

static bool absent(sxml_byte_view name) {
    const char *const names[] = {
        "schema-aware", "is-schema-aware", "accepts-typed-data", "supports-xinclude",
        "supports-streaming", "supports-dynamic-evaluation"
    };
    for (size_t i=0;i<sizeof(names)/sizeof(names[0]);++i) {
        if (sxml_byte_view_equals(name,sxml_byte_view_from_c_string(names[i]))) return true;
    }
    return false;
}

sxml_status sxml_system_property_read_value(const sxml_function_call *call,
                                             const sxml_system_property *property,
                                             sxml_atomic_datum *datum) {
    (void)call;
    *datum=property->value;
    if (property->value_kind==SXML_SYSTEM_PROPERTY_VALUE_PRODUCT_VERSION) {
        const sxml_byte_view version=sxml_byte_view_from_c_string(sxml_version_text());
        datum->datum_details.string=(sxml_string){.utf8=version,.codepoint_count=version.byte_count,.is_ascii=true};
    } else if (sxml_byte_view_equals(property->function_name,SXML_BYTE_VIEW_FROM_LITERAL("supports-dtd-attribute-typing"))) {
        datum->datum_details.boolean=true;
    } else if (property->value_type==SXML_TYPE_XS_BOOLEAN) {
        datum->datum_details.boolean=property->value_kind==SXML_SYSTEM_PROPERTY_VALUE_GIVEN &&
            datum->datum_details.boolean && !absent(property->function_name) && !absent(property->xslt_name);
    }
    return SXML_STATUS_OK;
}
