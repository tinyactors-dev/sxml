/*
 * The exports of sxml.wasm for XQuery, XSLT, XSD, Schematron and EXI
 * (D216, D238, D272, D323, D333),
 * each the host shim function of the same name with sxml_host_ in place
 * of sxml_javascript_. Golden file: sxml_javascript_exports.c.
 */
#include "sxml_javascript.h"

#include "sxml_host.h"

#include <stdint.h>

SXML_JAVASCRIPT_EXPORT("sxml_javascript_query_compile")
sxml_host_query *sxml_javascript_query_compile(sxml_host_processor *processor,
                                               const sxml_host_query_compile_request *request) {
    return sxml_host_query_compile(processor, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_query_destroy")
void sxml_javascript_query_destroy(sxml_host_query *query) {
    sxml_host_query_destroy(query);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_query_is_updating")
uint32_t sxml_javascript_query_is_updating(const sxml_host_query *query) {
    return sxml_host_query_is_updating(query);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_query_evaluate")
sxml_host_value *sxml_javascript_query_evaluate(sxml_host_query *query,
                                                sxml_host_query_evaluate_request *request) {
    return sxml_host_query_evaluate(query, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_query_serialize")
uint32_t sxml_javascript_query_serialize(sxml_host_query *query, const sxml_host_value *value) {
    return sxml_host_query_serialize(query, value);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_stylesheet_compile")
sxml_host_stylesheet *sxml_javascript_stylesheet_compile(
    sxml_host_processor *processor, const sxml_host_stylesheet_compile_request *request) {
    return sxml_host_stylesheet_compile(processor, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_compile_reports_of")
const sxml_host_side_result_list *sxml_javascript_compile_reports_of(
    sxml_host_processor *processor) {
    return sxml_host_compile_reports_of(processor);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_stylesheet_destroy")
void sxml_javascript_stylesheet_destroy(sxml_host_stylesheet *stylesheet) {
    sxml_host_stylesheet_destroy(stylesheet);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_stylesheet_transform")
sxml_host_value *sxml_javascript_stylesheet_transform(sxml_host_stylesheet *stylesheet,
                                                      sxml_host_transform_request *request) {
    return sxml_host_stylesheet_transform(stylesheet, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schema_create")
sxml_host_schema *sxml_javascript_schema_create(sxml_host_processor *processor) {
    return sxml_host_schema_create(processor);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schema_destroy")
void sxml_javascript_schema_destroy(sxml_host_schema *schema) {
    sxml_host_schema_destroy(schema);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schema_compile")
uint32_t sxml_javascript_schema_compile(sxml_host_schema *schema,
                                        sxml_host_schema_compile_request *request) {
    return sxml_host_schema_compile(schema, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schema_validate")
sxml_host_value *sxml_javascript_schema_validate(sxml_host_schema *schema,
                                                 sxml_host_validate_request *request) {
    return sxml_host_schema_validate(schema, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schematron_create")
sxml_host_schematron *sxml_javascript_schematron_create(sxml_host_processor *processor) {
    return sxml_host_schematron_create(processor);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schematron_destroy")
void sxml_javascript_schematron_destroy(sxml_host_schematron *schematron) {
    sxml_host_schematron_destroy(schematron);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schematron_compile")
uint32_t sxml_javascript_schematron_compile(sxml_host_schematron *schematron,
                                            sxml_host_schematron_compile_request *request) {
    return sxml_host_schematron_compile(schematron, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schematron_describe")
void sxml_javascript_schematron_describe(const sxml_host_schematron *schematron,
                                         sxml_host_schematron_description *description) {
    sxml_host_schematron_describe(schematron, description);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schematron_validate")
uint32_t sxml_javascript_schematron_validate(
    sxml_host_schematron *schematron, const sxml_host_schematron_validate_request *request) {
    return sxml_host_schematron_validate(schematron, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_exi_encode")
uint32_t sxml_javascript_exi_encode(sxml_host_processor *processor,
                                    const sxml_host_exi_encode_request *request) {
    return sxml_host_exi_encode(processor, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_exi_parse")
sxml_host_value *sxml_javascript_exi_parse(sxml_host_processor *processor,
                                           const sxml_host_exi_parse_request *request) {
    return sxml_host_exi_parse(processor, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_query_save")
uint32_t sxml_javascript_query_save(sxml_host_query *query) {
    return sxml_host_query_save(query);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_query_load")
sxml_host_query *sxml_javascript_query_load(sxml_host_processor *processor,
                                            const sxml_byte_view *image) {
    return sxml_host_query_load(processor, image);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_query_disassemble")
uint32_t sxml_javascript_query_disassemble(sxml_host_query *query,
                                           const sxml_host_disassemble_request *request) {
    return sxml_host_query_disassemble(query, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_stylesheet_save")
uint32_t sxml_javascript_stylesheet_save(sxml_host_stylesheet *stylesheet) {
    return sxml_host_stylesheet_save(stylesheet);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_stylesheet_load")
sxml_host_stylesheet *sxml_javascript_stylesheet_load(sxml_host_processor *processor,
                                                      const sxml_byte_view *image) {
    return sxml_host_stylesheet_load(processor, image);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_stylesheet_disassemble")
uint32_t sxml_javascript_stylesheet_disassemble(sxml_host_stylesheet *stylesheet,
                                                const sxml_host_disassemble_request *request) {
    return sxml_host_stylesheet_disassemble(stylesheet, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schematron_save")
uint32_t sxml_javascript_schematron_save(sxml_host_schematron *schematron) {
    return sxml_host_schematron_save(schematron);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schematron_load")
sxml_host_schematron *sxml_javascript_schematron_load(sxml_host_processor *processor,
                                                      const sxml_byte_view *image) {
    return sxml_host_schematron_load(processor, image);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_schematron_disassemble")
uint32_t sxml_javascript_schematron_disassemble(sxml_host_schematron *schematron,
                                                const sxml_host_disassemble_request *request) {
    return sxml_host_schematron_disassemble(schematron, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_bundle_open")
uint32_t sxml_javascript_bundle_open(const sxml_byte_view *archive,
                                     const sxml_host_bundle_open_options *options,
                                     sxml_host_bundle **bundle) {
    return sxml_host_bundle_open(archive, options, bundle);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_bundle_destroy")
void sxml_javascript_bundle_destroy(sxml_host_bundle *bundle) {
    sxml_host_bundle_destroy(bundle);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_bundle_get_info")
uint32_t sxml_javascript_bundle_get_info(const sxml_host_bundle *bundle,
                                         sxml_host_bundle_info *info) {
    return sxml_host_bundle_get_info(bundle, info);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_bundle_get_entry")
uint32_t sxml_javascript_bundle_get_entry(const sxml_host_bundle *bundle, uint32_t entry_index,
                                          sxml_host_bundle_entry_info *entry) {
    return sxml_host_bundle_get_entry(bundle, entry_index, entry);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_bundle_find_uri")
uint32_t sxml_javascript_bundle_find_uri(const sxml_host_bundle *bundle, const sxml_byte_view *uri,
                                         uint32_t *entry_index) {
    return sxml_host_bundle_find_uri(bundle, uri, entry_index);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_bundle_read_entry")
uint32_t sxml_javascript_bundle_read_entry(const sxml_host_bundle *bundle, uint32_t entry_index,
                                           sxml_byte_view *bytes) {
    return sxml_host_bundle_read_entry(bundle, entry_index, bytes);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_processor_mount_bundle")
uint32_t sxml_javascript_processor_mount_bundle(sxml_host_processor *processor,
                                                const sxml_host_bundle *bundle) {
    return sxml_host_processor_mount_bundle(processor, bundle);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_processor_run_bundle")
sxml_host_value *sxml_javascript_processor_run_bundle(
    sxml_host_processor *processor, const sxml_host_bundle_run_request *request) {
    return sxml_host_processor_run_bundle(processor, request);
}

SXML_JAVASCRIPT_EXPORT("sxml_javascript_bundle_write")
uint32_t sxml_javascript_bundle_write(sxml_host_processor *processor,
                                      const sxml_host_bundle_write_request *request) {
    return sxml_host_bundle_write(processor, request);
}
