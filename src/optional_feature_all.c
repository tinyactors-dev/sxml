/*
 * Registry of all optional features (sxml_all_optional_features).
 * Kept in its own translation unit (D227) so linking sxml_processor_create
 * (which calls sxml_optional_feature_view_is_valid in src/optional_feature.c)
 * does not pull unused optional features or Tree-sitter grammars into minimal
 * C embedders and VM-only `.fast` native executables.
 */
#include "optional_feature_internal.h"
#include "sxml/processor.h"

static const sxml_optional_feature sxml_every_optional_feature[] = {
    {.definition = &sxml_test_feature_definition},
    {.definition = &sxml_expath_binary_feature_definition},
    {.definition = &sxml_html_feature_definition},
    {.definition = &sxml_xslt_transform_feature_definition},
    {.definition = &sxml_timezone_database_feature_definition},
    {.definition = &sxml_dtd_validation_feature_definition},
    {.definition = &sxml_uca_collation_feature_definition},
    {.definition = &sxml_full_text_feature_definition},
    {.definition = &sxml_invisible_xml_feature_definition},
    {.definition = &sxml_localization_feature_definition},
    {.definition = &sxml_builtin_schemas_feature_definition},
    {.definition = &sxml_source_code_feature_definition},
    {.definition = &sxml_exi_feature_definition},
    {.definition = &sxml_graph_feature_definition},
    {.definition = &sxml_lex_feature_definition},
};

sxml_optional_feature_view sxml_all_optional_features(void) {
    return (sxml_optional_feature_view){
        .optional_features = sxml_every_optional_feature,
        .optional_feature_count =
            sizeof(sxml_every_optional_feature) / sizeof(sxml_every_optional_feature[0])};
}
