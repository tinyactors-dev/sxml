/*
 * The resource table of a QT4 test case (resource_table.h). Imitates the
 * suite resolver it replaces in test_run.c (packet 1.25) and the table
 * resolver of src/processor.c.
 */
#include "resource_table.h"

#include <string.h>

#define SXML_TEXT(literal) SXML_BYTE_VIEW_FROM_LITERAL(literal)

static const sxml_byte_view sxml_qt4_empty_text = {.bytes = NULL,
                                                   .byte_count = 0};

/* The URI scheme and authority of suite files: file:///SUITE-PATH. */
#define SXML_QT4_SUITE_URI_PREFIX "file:///"

/* A file to serve as bytes. */
typedef struct sxml_qt4_served_file {
    sxml_byte_view file_path;
    sxml_byte_view encoding;
} sxml_qt4_served_file;

/* Reads the file into *resource as BYTES, or marks it not available when
   it cannot be read. */
static sxml_status sxml_qt4_serve_file(const sxml_qt4_resource_table *table,
                                       sxml_qt4_served_file file,
                                       sxml_resource *resource) {
    sxml_byte_view contents = sxml_qt4_empty_text;
    const sxml_status status = sxml_qt4_catalog_read_file(
        table->catalog,
        &(sxml_qt4_file_request){.suite_path = file.file_path,
                                 .allocator = table->allocator},
        &contents);
    if (status == SXML_STATUS_INPUT_OUTPUT_FAILED) {
        resource->description = SXML_TEXT("The file cannot be read");
        return SXML_STATUS_OK;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    resource->resource_form = SXML_RESOURCE_FORM_BYTES;
    resource->content = contents;
    resource->encoding_name = file.encoding;
    return SXML_STATUS_OK;
}

/* Serves file:///SUITE-PATH; any other URI is not available. */
static sxml_status
sxml_qt4_serve_suite_file(const sxml_qt4_resource_table *table,
                          sxml_byte_view uri, sxml_resource *resource) {
    const sxml_byte_view prefix = SXML_TEXT(SXML_QT4_SUITE_URI_PREFIX);
    if (uri.byte_count <= prefix.byte_count ||
        memcmp(uri.bytes, prefix.bytes, prefix.byte_count) != 0) {
        resource->description =
            SXML_TEXT("The QT4 driver serves only the suite's files and the "
                      "environment's resources");
        return SXML_STATUS_OK;
    }
    return sxml_qt4_serve_file(
        table,
        (sxml_qt4_served_file){
            .file_path = {.bytes = uri.bytes + prefix.byte_count,
                          .byte_count = uri.byte_count - prefix.byte_count},
            .encoding = sxml_qt4_empty_text},
        resource);
}

/* The URI prefix of the timezone database's files, and where the driver
   keeps them: the vendored tzdata beside the suite (third_party/tzdata,
   D209). */
#define SXML_QT4_TIMEZONE_URI_PREFIX "urn:sxml:timezone-data:"
#define SXML_QT4_TIMEZONE_DIRECTORY "../tzdata/zoneinfo/"

enum { SXML_QT4_TIMEZONE_PATH_CAPACITY = 320 };

/* TIMEZONE_DATA: urn:sxml:timezone-data:PATH as the suite path
   ../tzdata/zoneinfo/PATH; sxml has checked PATH (processor.h). */
static sxml_status
sxml_qt4_serve_timezone_data(const sxml_qt4_resource_table *table,
                             sxml_byte_view uri, sxml_resource *resource) {
    const sxml_byte_view prefix = SXML_TEXT(SXML_QT4_TIMEZONE_URI_PREFIX);
    const sxml_byte_view directory = SXML_TEXT(SXML_QT4_TIMEZONE_DIRECTORY);
    if (uri.byte_count <= prefix.byte_count ||
        memcmp(uri.bytes, prefix.bytes, prefix.byte_count) != 0 ||
        uri.byte_count - prefix.byte_count + directory.byte_count >
            SXML_QT4_TIMEZONE_PATH_CAPACITY) {
        resource->description =
            SXML_TEXT("Not a file of the timezone database");
        return SXML_STATUS_OK;
    }
    uint8_t path[SXML_QT4_TIMEZONE_PATH_CAPACITY];
    const size_t name_byte_count = uri.byte_count - prefix.byte_count;
    memcpy(path, directory.bytes, directory.byte_count);
    memcpy(path + directory.byte_count, uri.bytes + prefix.byte_count,
           name_byte_count);
    return sxml_qt4_serve_file(
        table,
        (sxml_qt4_served_file){
            .file_path = {.bytes = path,
                          .byte_count = directory.byte_count + name_byte_count},
            .encoding = sxml_qt4_empty_text},
        resource);
}

/* The URI prefixes of CLDR's files (processor.h,
   SXML_RESOURCE_KIND_COLLATION_DATA and SXML_RESOURCE_KIND_LOCALE_DATA),
   and where the driver keeps them: the vendored subset beside the suite
   (third_party/cldr, packets 7.15b and 7.17). */
#define SXML_QT4_COLLATION_URI_PREFIX "urn:sxml:collation-data:"
#define SXML_QT4_LOCALE_URI_PREFIX "urn:sxml:locale-data:"
#define SXML_QT4_CLDR_DIRECTORY "../cldr/common/"

static bool sxml_qt4_has_prefix(sxml_byte_view uri, sxml_byte_view prefix) {
    return uri.byte_count > prefix.byte_count &&
           memcmp(uri.bytes, prefix.bytes, prefix.byte_count) == 0;
}

/* COLLATION_DATA and LOCALE_DATA: urn:sxml:collation-data:PATH or
   urn:sxml:locale-data:PATH as the suite path ../cldr/common/PATH, for a
   PATH of letters, digits, "_", "." and "/" without "..". */
static sxml_status
sxml_qt4_serve_cldr_file(const sxml_qt4_resource_table *table,
                         sxml_byte_view uri, sxml_resource *resource) {
    const sxml_byte_view prefix =
        sxml_qt4_has_prefix(uri, SXML_TEXT(SXML_QT4_COLLATION_URI_PREFIX))
            ? SXML_TEXT(SXML_QT4_COLLATION_URI_PREFIX)
            : SXML_TEXT(SXML_QT4_LOCALE_URI_PREFIX);
    const sxml_byte_view directory = SXML_TEXT(SXML_QT4_CLDR_DIRECTORY);
    const sxml_byte_view name = {.bytes = uri.bytes + prefix.byte_count,
                                 .byte_count = uri.byte_count - prefix.byte_count};
    bool is_plain = name.byte_count + directory.byte_count <=
                    SXML_QT4_TIMEZONE_PATH_CAPACITY;
    for (size_t byte_index = 0; is_plain && byte_index < name.byte_count;
         byte_index += 1) {
        const uint8_t byte = name.bytes[byte_index];
        is_plain = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
                   (byte >= '0' && byte <= '9') || byte == '_' || byte == '/' ||
                   (byte == '.' && (byte_index + 1 == name.byte_count ||
                                    name.bytes[byte_index + 1] != '.'));
    }
    if (!is_plain) {
        resource->description = SXML_TEXT("Not a file of CLDR");
        return SXML_STATUS_OK;
    }
    uint8_t path[SXML_QT4_TIMEZONE_PATH_CAPACITY];
    memcpy(path, directory.bytes, directory.byte_count);
    memcpy(path + directory.byte_count, name.bytes, name.byte_count);
    return sxml_qt4_serve_file(
        table,
        (sxml_qt4_served_file){
            .file_path = {.bytes = path,
                          .byte_count = directory.byte_count + name.byte_count},
            .encoding = sxml_qt4_empty_text},
        resource);
}

/* One request to the table, with the URI it is matched by. */
typedef struct sxml_qt4_table_request {
    const sxml_qt4_resource_table *table;
    const sxml_resource_request *request;
    sxml_byte_view uri;
} sxml_qt4_table_request;

/* TEXT and BINARY: the environment's resources first. */
static sxml_status
sxml_qt4_serve_resource(const sxml_qt4_table_request *table_request,
                        sxml_resource *resource) {
    const sxml_qt4_resource_table *table = table_request->table;
    const sxml_resource_request *request = table_request->request;
    const sxml_byte_view uri = table_request->uri;
    const sxml_qt4_served_resource_view resources = table->served_resources;
    for (size_t resource_index = 0;
         resource_index < resources.served_resource_count;
         resource_index += 1) {
        const sxml_qt4_served_resource *served =
            &resources.served_resources[resource_index];
        if (sxml_byte_view_equals(served->uri, uri)) {
            /* A binary resource is taken as it is (F&O 4.0,
               "fn:unparsed-binary"): no encoding. */
            return sxml_qt4_serve_file(
                table,
                (sxml_qt4_served_file){
                    .file_path = served->file_path,
                    .encoding = request->resource_kind ==
                                        SXML_RESOURCE_KIND_TEXT
                                    ? served->encoding
                                    : sxml_qt4_empty_text},
                resource);
        }
    }
    return sxml_qt4_serve_suite_file(table, uri, resource);
}

/* FULL_TEXT_STOP_WORDS and FULL_TEXT_THESAURUS (packet 7.12c, D214): by
   URI, the environment's resources, as for text; the defaults those of
   the XQFTTS catalog (ft/TestSources/XQFTTSCatalog.xml): its default stop
   word list is stopwords.txt (stopwords1def), and its default thesaurus,
   defaultthes.xml, is not in the suite, so there is none. */
static sxml_status
sxml_qt4_serve_full_text(const sxml_qt4_table_request *table_request,
                         sxml_resource *resource) {
    const sxml_resource_request *request = table_request->request;
    if (request->uri_reference.byte_count != 0 ||
        request->absolute_uri.byte_count != 0) {
        return sxml_qt4_serve_resource(table_request, resource);
    }
    if (request->resource_kind == SXML_RESOURCE_KIND_FULL_TEXT_STOP_WORDS) {
        return sxml_qt4_serve_file(
            table_request->table,
            (sxml_qt4_served_file){
                .file_path = SXML_TEXT("ft/TestSources/stopwords.txt"),
                .encoding = sxml_qt4_empty_text},
            resource);
    }
    resource->description = SXML_TEXT("The suite has no default thesaurus");
    return SXML_STATUS_OK;
}

/* COLLECTION and URI_COLLECTION. */
static void
sxml_qt4_serve_collection(const sxml_qt4_table_request *table_request,
                          sxml_resource *resource) {
    const sxml_resource_request *request = table_request->request;
    const sxml_byte_view uri = table_request->uri;
    const sxml_qt4_served_collection_view collections =
        table_request->table->served_collections;
    for (size_t collection_index = 0;
         collection_index < collections.served_collection_count;
         collection_index += 1) {
        const sxml_qt4_served_collection *served =
            &collections.served_collections[collection_index];
        const bool is_match = request->is_default_collection
                                  ? served->is_default
                                  : !served->is_default &&
                                        sxml_byte_view_equals(served->uri, uri);
        if (!is_match) {
            continue;
        }
        const sxml_sequence items =
            request->resource_kind == SXML_RESOURCE_KIND_COLLECTION
                ? served->items
                : served->uris;
        /* sxml takes the reference (processor.h, sxml_resource). */
        sxml_sequence_retain(items);
        resource->resource_form = SXML_RESOURCE_FORM_SEQUENCE;
        resource->items = items;
        return;
    }
    resource->description =
        SXML_TEXT("The environment has no such collection");
}

/* The last segment of a URI reference: what follows its last "/". */
static sxml_byte_view sxml_qt4_last_segment(sxml_byte_view reference) {
    if (reference.byte_count == 0) {
        return reference;
    }
    size_t start = 0;
    for (size_t byte_index = 0; byte_index < reference.byte_count;
         byte_index += 1) {
        if (reference.bytes[byte_index] == '/') {
            start = byte_index + 1;
        }
    }
    return (sxml_byte_view){.bytes = reference.bytes + start,
                            .byte_count = reference.byte_count - start};
}

/* The most modules of one namespace an import without hints is answered
   with as a list (the suite has two). */
#define SXML_QT4_LISTED_MODULE_LIMIT 8

typedef struct sxml_qt4_module_listing {
    /* The resource that receives the list. */
    sxml_resource *resource;
    /* True when the resource was filled with the list. */
    bool is_listed;
} sxml_qt4_module_listing;

/* XQUERY_MODULE without a hint, when the test case has several modules of
   the namespace: their file URIs, as a SEQUENCE of xs:anyURI items
   (include/sxml/processor.h), which sxml asks for one by one; false in
   listing->is_listed when there are fewer than two. */
static sxml_status
sxml_qt4_list_modules(const sxml_qt4_table_request *table_request,
                      sxml_qt4_module_listing *listing) {
    sxml_resource *resource = listing->resource;
    bool *is_listed = &listing->is_listed;
    const sxml_resource_request *request = table_request->request;
    const sxml_qt4_served_module_view modules =
        table_request->table->served_modules;
    sxml_item items[SXML_QT4_LISTED_MODULE_LIMIT];
    size_t item_count = 0;
    *is_listed = false;
    if (request->processor == NULL) {
        return SXML_STATUS_OK;
    }
    sxml_item_heap *item_heap = sxml_processor_get_item_heap(request->processor);
    sxml_status status = SXML_STATUS_OK;
    size_t module_count = 0;
    for (size_t module_index = 0; module_index < modules.served_module_count;
         module_index += 1) {
        module_count += sxml_byte_view_equals(
                            modules.served_modules[module_index].namespace_uri,
                            request->target_namespace_uri)
                            ? 1U
                            : 0U;
    }
    if (module_count < 2 || module_count > SXML_QT4_LISTED_MODULE_LIMIT ||
        item_heap == NULL) {
        return SXML_STATUS_OK;
    }
    for (size_t module_index = 0;
         status == SXML_STATUS_OK && module_index < modules.served_module_count;
         module_index += 1) {
        const sxml_qt4_served_module *module = &modules.served_modules[module_index];
        if (!sxml_byte_view_equals(module->namespace_uri,
                                   request->target_namespace_uri)) {
            continue;
        }
        sxml_string string = {.utf8 = sxml_qt4_empty_text,
                              .codepoint_count = 0,
                              .is_ascii = true};
        status = sxml_string_from_utf8(module->file_uri, &string);
        if (status == SXML_STATUS_OK) {
            status = sxml_atomic_item_make(
                item_heap,
                &(sxml_atomic_item_request){
                    .type = {.index = SXML_TYPE_XS_ANY_URI},
                    .datum = {.datum_kind = SXML_DATUM_KIND_STRING,
                              .datum_details = {.string = string}}},
                &items[item_count]);
        }
        if (status == SXML_STATUS_OK) {
            item_count += 1;
        }
    }
    sxml_sequence locations = sxml_sequence_empty();
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_make_vector(
            item_heap, (sxml_item_view){.items = items, .item_count = item_count},
            &locations);
    }
    for (size_t item_index = 0; item_index < item_count; item_index += 1) {
        sxml_item_release(items[item_index]);
    }
    if (status == SXML_STATUS_OK) {
        /* sxml takes the reference (processor.h, sxml_resource). */
        resource->resource_form = SXML_RESOURCE_FORM_SEQUENCE;
        resource->items = locations;
        *is_listed = true;
    }
    return status;
}

/* XQUERY_MODULE: the module of the target namespace that the location
   hint picks out best; without a hint, every module of the namespace
   when there are several. */
static sxml_status
sxml_qt4_serve_module(const sxml_qt4_table_request *table_request,
                      sxml_resource *resource) {
    const sxml_resource_request *request = table_request->request;
    const sxml_qt4_served_module_view modules =
        table_request->table->served_modules;
    const sxml_byte_view hint = request->uri_reference;
    if (hint.byte_count == 0) {
        sxml_qt4_module_listing listing = {.resource = resource,
                                           .is_listed = false};
        const sxml_status status =
            sxml_qt4_list_modules(table_request, &listing);
        if (status != SXML_STATUS_OK || listing.is_listed) {
            return status;
        }
    }
    const sxml_byte_view hint_name = sxml_qt4_last_segment(hint);
    const sxml_qt4_served_module *chosen = NULL;
    /* 0: the first of the namespace, 1: by file name, 2: by location. */
    int chosen_rank = -1;
    for (size_t module_index = 0; module_index < modules.served_module_count;
         module_index += 1) {
        const sxml_qt4_served_module *module =
            &modules.served_modules[module_index];
        if (!sxml_byte_view_equals(module->namespace_uri,
                                   request->target_namespace_uri)) {
            continue;
        }
        int rank = 0;
        if (hint.byte_count != 0 && module->location.byte_count != 0 &&
            (sxml_byte_view_equals(module->location, hint) ||
             sxml_byte_view_equals(module->location, request->absolute_uri))) {
            rank = 2;
        } else if (hint_name.byte_count != 0 &&
                   sxml_byte_view_equals(
                       sxml_qt4_last_segment(module->file_path), hint_name)) {
            rank = 1;
        }
        if (rank > chosen_rank) {
            chosen = module;
            chosen_rank = rank;
        }
    }
    if (chosen == NULL) {
        /* A location hint the test case declares no module for, such as
           an import in fn:load-xquery-module's content: the suite's file
           at the hint, resolved (sxml checks its target namespace). */
        if (request->absolute_uri.byte_count != 0) {
            const sxml_status status =
                sxml_qt4_serve_suite_file(table_request->table, request->absolute_uri, resource);
            if (status != SXML_STATUS_OK ||
                resource->resource_form != SXML_RESOURCE_FORM_NONE) {
                if (status == SXML_STATUS_OK) {
                    resource->resource_uri = request->absolute_uri;
                }
                return status;
            }
        }
        resource->description =
            SXML_TEXT("The test case has no module of that namespace");
        return SXML_STATUS_OK;
    }
    const sxml_status status = sxml_qt4_serve_file(
        table_request->table,
        (sxml_qt4_served_file){.file_path = chosen->file_path,
                               .encoding = sxml_qt4_empty_text},
        resource);
    if (status == SXML_STATUS_OK &&
        resource->resource_form == SXML_RESOURCE_FORM_BYTES) {
        resource->resource_uri = chosen->file_uri;
    }
    return status;
}

/* SCHEMA_DOCUMENT: a suite file, else the environment's source of the
   URI, else the environment's schema of the target namespace. */
static sxml_status
sxml_qt4_serve_schema(const sxml_qt4_table_request *table_request,
                      sxml_resource *resource) {
    const sxml_qt4_resource_table *table = table_request->table;
    sxml_status status =
        sxml_qt4_serve_suite_file(table, table_request->uri, resource);
    if (status != SXML_STATUS_OK ||
        resource->resource_form != SXML_RESOURCE_FORM_NONE) {
        return status;
    }
    const sxml_qt4_served_resource_view sources = table->served_sources;
    for (size_t source_index = 0; source_index < sources.served_resource_count;
         source_index += 1) {
        const sxml_qt4_served_resource *source = &sources.served_resources[source_index];
        if (sxml_byte_view_equals(source->uri, table_request->uri)) {
            return sxml_qt4_serve_file(
                table,
                (sxml_qt4_served_file){.file_path = source->file_path,
                                       .encoding = sxml_qt4_empty_text},
                resource);
        }
    }
    const sxml_qt4_served_schema_view schemas = table->served_schemas;
    for (size_t schema_index = 0; schema_index < schemas.served_schema_count;
         schema_index += 1) {
        const sxml_qt4_served_schema *schema =
            &schemas.served_schemas[schema_index];
        if (!sxml_byte_view_equals(
                schema->namespace_uri,
                table_request->request->target_namespace_uri)) {
            continue;
        }
        status = sxml_qt4_serve_file(
            table,
            (sxml_qt4_served_file){.file_path = schema->file_path,
                                   .encoding = sxml_qt4_empty_text},
            resource);
        if (status == SXML_STATUS_OK &&
            resource->resource_form == SXML_RESOURCE_FORM_BYTES) {
            resource->resource_uri = schema->file_uri;
        }
        return status;
    }
    resource->description =
        SXML_TEXT("The environment has no schema of that namespace");
    return SXML_STATUS_OK;
}

static sxml_status
sxml_qt4_resolve_from_table(void *state, const sxml_resource_request *request,
                            sxml_resource *resource) {
    const sxml_qt4_resource_table *table = state;
    const sxml_byte_view uri = request->absolute_uri.byte_count != 0
                                   ? request->absolute_uri
                                   : request->uri_reference;
    memset(resource, 0, sizeof *resource);
    resource->resource_form = SXML_RESOURCE_FORM_NONE;
    const sxml_qt4_table_request table_request = {
        .table = table, .request = request, .uri = uri};
    switch (request->resource_kind) {
    case SXML_RESOURCE_KIND_XML_DOCUMENT:
    case SXML_RESOURCE_KIND_EXTERNAL_ENTITY:
        /* External DTDs and entities are suite files too (D199). */
        return sxml_qt4_serve_suite_file(table, uri, resource);
    case SXML_RESOURCE_KIND_TEXT:
    case SXML_RESOURCE_KIND_BINARY:
        return sxml_qt4_serve_resource(&table_request, resource);
    case SXML_RESOURCE_KIND_COLLECTION:
    case SXML_RESOURCE_KIND_URI_COLLECTION:
        sxml_qt4_serve_collection(&table_request, resource);
        return SXML_STATUS_OK;
    case SXML_RESOURCE_KIND_XQUERY_MODULE:
        return sxml_qt4_serve_module(&table_request, resource);
    case SXML_RESOURCE_KIND_SCHEMA_DOCUMENT:
        return sxml_qt4_serve_schema(&table_request, resource);
    case SXML_RESOURCE_KIND_XSLT_MODULE:
        /* The modules a stylesheet of fn:transform includes and imports
           (packet 7.11, D203): the suite's files, as for documents. */
        return sxml_qt4_serve_suite_file(table, uri, resource);
    case SXML_RESOURCE_KIND_TIMEZONE_DATA:
        return sxml_qt4_serve_timezone_data(table, uri, resource);
    case SXML_RESOURCE_KIND_COLLATION_DATA:
        /* The CLDR root collation and the CLDR collations of languages:
           the vendored subset beside the suite (third_party/cldr, packet
           7.15b); the DUCET: the vendored copy (third_party/
           unicode-collation, D213). */
        if (sxml_qt4_has_prefix(uri, SXML_TEXT(SXML_QT4_COLLATION_URI_PREFIX))) {
            return sxml_qt4_serve_cldr_file(table, uri, resource);
        }
        if (sxml_byte_view_equals(
                uri, SXML_TEXT("http://www.unicode.org/Public/UCA/16.0.0/"
                               "allkeys.txt"))) {
            return sxml_qt4_serve_file(
                table,
                (sxml_qt4_served_file){
                    .file_path = SXML_TEXT("../unicode-collation/allkeys.txt"),
                    .encoding = sxml_qt4_empty_text},
                resource);
        }
        resource->description = SXML_TEXT("The driver has no such collation data");
        return SXML_STATUS_OK;
    case SXML_RESOURCE_KIND_LOCALE_DATA:
        /* The CLDR names, spell-out rules and supplemental data of the
           localization feature (packet 7.17, D221): the vendored subset. */
        if (sxml_qt4_has_prefix(uri, SXML_TEXT(SXML_QT4_LOCALE_URI_PREFIX))) {
            return sxml_qt4_serve_cldr_file(table, uri, resource);
        }
        resource->description = SXML_TEXT("The driver has no such locale data");
        return SXML_STATUS_OK;
    case SXML_RESOURCE_KIND_FULL_TEXT_STOP_WORDS:
    case SXML_RESOURCE_KIND_FULL_TEXT_THESAURUS:
        return sxml_qt4_serve_full_text(&table_request, resource);
    case SXML_RESOURCE_KIND_EXI_SCHEMA:
        /* The QT4 suite has no EXI cases (D333). */
        resource->description = SXML_TEXT("The QT4 driver serves no EXI schemas");
        return SXML_STATUS_OK;
    case SXML_RESOURCE_KIND_XSLT_PACKAGE:
        break;
    }
    resource->description =
        SXML_TEXT("The QT4 driver serves no XSLT packages");
    return SXML_STATUS_OK;
}

static void sxml_qt4_release_from_table(void *state,
                                        const sxml_resource *resource) {
    const sxml_qt4_resource_table *table = state;
    if (resource->resource_form == SXML_RESOURCE_FORM_BYTES) {
        sxml_allocator_release(table->allocator,
                               (void *)resource->content.bytes);
    }
}

static const sxml_resource_resolver_operations
    sxml_qt4_resource_table_operations = {
        .resolve = sxml_qt4_resolve_from_table,
        .release = sxml_qt4_release_from_table,
};

sxml_resource_resolver
sxml_qt4_resource_table_resolver(const sxml_qt4_resource_table *table) {
    return (sxml_resource_resolver){
        .state = (void *)table, .operations = &sxml_qt4_resource_table_operations};
}
