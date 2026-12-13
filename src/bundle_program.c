/*
 * The program of a bundle entry (include/sxml/bundle.h, "Programs";
 * D343): the entry a request names, in the language it runs as, loaded
 * from its .sxmlc image or compiled from its source, the way the CLI's
 * sxml run and every binding make one. Evaluating it is the caller's.
 */
#include "sxml/bundle.h"

#include "xdm_internal.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

/* The language an entry of kind runs as; NONE for data. */
static sxml_program_language sxml_bundle_kind_language(sxml_bundle_entry_kind kind) {
    switch (kind) {
    case SXML_BUNDLE_ENTRY_KIND_XPATH:
        return SXML_PROGRAM_LANGUAGE_XPATH;
    case SXML_BUNDLE_ENTRY_KIND_XQUERY:
        return SXML_PROGRAM_LANGUAGE_XQUERY;
    case SXML_BUNDLE_ENTRY_KIND_XSLT:
        return SXML_PROGRAM_LANGUAGE_XSLT;
    case SXML_BUNDLE_ENTRY_KIND_SCHEMATRON:
        return SXML_PROGRAM_LANGUAGE_SCHEMATRON;
    case SXML_BUNDLE_ENTRY_KIND_NONE:
    case SXML_BUNDLE_ENTRY_KIND_XML:
    case SXML_BUNDLE_ENTRY_KIND_JSON:
    case SXML_BUNDLE_ENTRY_KIND_TEXT:
    case SXML_BUNDLE_ENTRY_KIND_BINARY:
    case SXML_BUNDLE_ENTRY_KIND_SCHEMA:
    case SXML_BUNDLE_ENTRY_KIND_IXML:
    case SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA:
    case SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA:
    case SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA:
        break;
    }
    return SXML_PROGRAM_LANGUAGE_NONE;
}

/* The entry a request names and the language it runs as. */
typedef struct sxml_bundle_program_entry {
    sxml_bundle_entry_info info;
    sxml_byte_view payload;
    sxml_program_language language;
} sxml_bundle_program_entry;

static sxml_status sxml_bundle_program_find(const sxml_bundle_program_request *request,
                                            sxml_bundle_program_entry *entry) {
    sxml_bundle_info bundle_info;
    memset(&bundle_info, 0, sizeof bundle_info);
    sxml_status status = sxml_bundle_get_info(request->bundle, &bundle_info);
    const bool is_entrypoint = request->entry_uri.byte_count == 0;
    const sxml_byte_view uri = is_entrypoint ? bundle_info.entrypoint_uri : request->entry_uri;
    if (status == SXML_STATUS_OK && uri.byte_count == 0) {
        status = SXML_STATUS_INVALID_ARGUMENT;
    }
    size_t entry_index = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_bundle_find_uri(request->bundle, uri, &entry_index);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_bundle_get_entry(request->bundle, entry_index, &entry->info);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_bundle_read_entry(request->bundle, entry_index, &entry->payload);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    entry->language = request->language;
    if (entry->language == SXML_PROGRAM_LANGUAGE_NONE && is_entrypoint) {
        entry->language = bundle_info.entrypoint_language;
    }
    if (entry->language == SXML_PROGRAM_LANGUAGE_NONE) {
        entry->language = sxml_bundle_kind_language(entry->info.kind);
    }
    return entry->language == SXML_PROGRAM_LANGUAGE_NONE ? SXML_STATUS_INVALID_ARGUMENT
                                                         : SXML_STATUS_OK;
}

sxml_status sxml_bundle_program_create(sxml_allocator allocator,
                                       const sxml_bundle_program_request *request,
                                       sxml_bundle_program *program) {
    if (program == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    memset(program, 0, sizeof *program);
    if (request == NULL || request->processor == NULL || request->bundle == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_bundle_program_entry entry;
    memset(&entry, 0, sizeof entry);
    sxml_status status = sxml_bundle_program_find(request, &entry);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const bool is_image = sxml_program_image_has_magic(entry.payload);
    /* The entry's URI is the static base URI when it is absolute. */
    const sxml_byte_view base_uri = sxml_uri_has_scheme(entry.info.uri)
                                        ? entry.info.uri
                                        : (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    const sxml_program_load_request load = {.processor = request->processor,
                                            .image_bytes = entry.payload};
    sxml_bundle_program made;
    memset(&made, 0, sizeof made);
    made.language = entry.language;
    switch (entry.language) {
    case SXML_PROGRAM_LANGUAGE_XPATH:
        status = is_image ? sxml_xpath_expression_load(allocator, &load, &made.expression)
                          : sxml_xpath_expression_create(
                                allocator,
                                &(sxml_xpath_expression_configuration){
                                    .processor = request->processor,
                                    .expression_text = entry.payload,
                                    .source_name = entry.info.uri,
                                    .static_context = {.static_base_uri = base_uri,
                                                       .variable_declarations = request->variable_declarations},
                                    .error_record = request->error_record},
                                &made.expression);
        break;
    case SXML_PROGRAM_LANGUAGE_XQUERY:
        status = is_image ? sxml_xquery_query_load(allocator, &load, &made.query)
                          : sxml_xquery_query_create(
                                allocator,
                                &(sxml_xquery_query_configuration){
                                    .processor = request->processor,
                                    .expression_text = entry.payload,
                                    .source_name = entry.info.uri,
                                    .static_context = {.static_base_uri = base_uri},
                                    .error_record = request->error_record},
                                &made.query);
        break;
    case SXML_PROGRAM_LANGUAGE_XSLT:
        status = is_image ? sxml_xslt_stylesheet_load(allocator, &load, &made.stylesheet)
                          : sxml_xslt_stylesheet_create(
                                allocator,
                                &(sxml_xslt_stylesheet_configuration){
                                    .processor = request->processor,
                                    .principal_module_source =
                                        SXML_XSLT_PRINCIPAL_MODULE_SOURCE_TEXT,
                                    .principal_module_text = entry.payload,
                                    .source_name = entry.info.uri,
                                    .static_context = {.static_base_uri = base_uri},
                                    .error_record = request->error_record},
                                &made.stylesheet);
        break;
    case SXML_PROGRAM_LANGUAGE_SCHEMATRON:
        status = is_image ? sxml_schematron_load(allocator, &load, &made.schematron)
                          : sxml_schematron_create(
                                allocator,
                                &(sxml_schematron_configuration){
                                    .processor = request->processor,
                                    .document_source = SXML_SCHEMATRON_DOCUMENT_SOURCE_TEXT,
                                    .document_text = entry.payload,
                                    .document_uri = entry.info.uri,
                                    .error_record = request->error_record},
                                &made.schematron);
        break;
    case SXML_PROGRAM_LANGUAGE_NONE:
    default:
        status = SXML_STATUS_INVALID_ARGUMENT;
        break;
    }
    if (status != SXML_STATUS_OK) {
        sxml_bundle_program_destroy(&made);
        return status;
    }
    *program = made;
    return SXML_STATUS_OK;
}

void sxml_bundle_program_destroy(sxml_bundle_program *program) {
    if (program == NULL) {
        return;
    }
    sxml_xpath_expression_destroy(program->expression);
    sxml_xquery_query_destroy(program->query);
    sxml_xslt_stylesheet_destroy(program->stylesheet);
    sxml_schematron_destroy(program->schematron);
    memset(program, 0, sizeof *program);
}
