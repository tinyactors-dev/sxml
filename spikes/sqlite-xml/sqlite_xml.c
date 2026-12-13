/*
 * A spike: sxml as a SQLite extension (README.md).
 *
 *   xmlb(doc)               XML text (or XDMB) -> XDMB blob
 *   xml(doc)                XDMB (or text) -> XML text
 *   xml_xpath(doc, expr)    XPath 4.0; one atomic item comes back as an
 *                           SQL integer, real or text, anything else
 *                           serialized (adaptive method); empty: NULL
 *   xml_exists(doc, expr)   boolean(expr) as 0 or 1, for WHERE
 *   xml_query(doc, query)   XQuery 4.0, serialized as the query declares
 *
 * doc is XML text or an XDMB blob; a blob is queried in place. Compiled
 * expressions are cached per statement with sqlite3_set_auxdata, so a
 * constant expression compiles once per statement, not once per row.
 * One sxml processor per connection.
 */
#include <sqlite3ext.h>
SQLITE_EXTENSION_INIT1

#include <stdlib.h>
#include <string.h>

#include "sxml/exi.h"
#include "sxml/memory.h"
#include "sxml/processor.h"
#include "sxml/schema.h"
#include "sxml/serialize.h"
#include "sxml/status.h"
#include "sxml/xdm.h"
#include "sxml/xml.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "xdmb.h"

/* As sxml xpath: entity expansion is bounded, nesting is not. */
enum { SQLITE_XML_MAXIMUM_EXPANSION_BYTE_COUNT = 4 * 1024 * 1024 };

/* What the spike owns to call core: a processor, the output buffer
   serializations go to, and the error record of its last operation
   (cleared when the next one starts). */
typedef struct sqlite_xml_core {
    sxml_allocator allocator;
    sxml_processor *processor;
    sxml_item_heap *heap;
    sxml_output_buffer *output;
    sxml_error_record error;
} sqlite_xml_core;

typedef struct sqlite_xml_connection {
    sqlite_xml_core core;
    /* xml_exi_schema: the schema and alignment of EXI streams whose header
       carries no options (schema-informed streams are stored without). */
    sxml_schema *exi_schema;
    uint32_t exi_alignment;
    /* xml_schema(xsd): the schema xmlb(doc, 'validate') validates with,
       and typed XDMB blobs are opened with. */
    sxml_schema *schema;
    /* What the last xmlparse wrote as an approximation. */
    size_t approximate_type_count;
    /* The xmlfiles table a running xmlquery/xmlexists reads (its third
       argument), NULL for none; and the database it is in. */
    char *files_table;
    sqlite3 *database;
    /* Turns XDMB and EXI rows into XML text for the resolver, which may
       not call the processor it resolves for (D71); no processor until
       the first such row. */
    sqlite_xml_core helper;
    /* The operators (sqlite3_xml_operators_init): a private in-memory
       connection with SQLite's own -> and ->>, which answers for every
       left operand that is not XML, and its two statements. */
    sqlite3 *json;
    /* xmlagg and xmlconcat: document { . } over the parts, and a
       fragment's nodes out of the element it was parsed in. */
    sxml_xquery_query *combine;
    sxml_xquery_query *fragment_nodes;
    sqlite3_stmt *json_arrow;
    sqlite3_stmt *json_double_arrow;
} sqlite_xml_connection;

/* Makes core's processor, with every optional feature, resolver and
   policy, and its output buffer; nothing is left on failure. */
static sxml_status sqlite_xml_core_create(sqlite_xml_core *core, sxml_resource_resolver resolver,
                                          sxml_source_location_policy policy) {
    *core = (sqlite_xml_core){.allocator = sxml_default_allocator()};
    sxml_status status = sxml_processor_create(
        core->allocator,
        &(sxml_processor_configuration){
            .allocator = core->allocator,
            .limits = {.xml_limits = {.maximum_entity_expansion_byte_count = SQLITE_XML_MAXIMUM_EXPANSION_BYTE_COUNT}},
            .resource_resolver = resolver,
            .clock = sxml_system_clock(),
            .optional_features = sxml_all_optional_features(),
            .source_location_policy = policy},
        &core->processor);
    if (status == SXML_STATUS_OK) {
        core->heap = sxml_processor_get_item_heap(core->processor);
        status = sxml_output_buffer_create(core->allocator,
                                           &(sxml_output_buffer_configuration){.allocator = core->allocator},
                                           &core->output);
    }
    if (status != SXML_STATUS_OK) {
        sxml_processor_destroy(core->processor);
        *core = (sqlite_xml_core){0};
    }
    return status;
}

/* Destroys what sqlite_xml_core_create made; a core without a processor
   is left alone. Everything made with the processor is gone by now. */
static void sqlite_xml_core_destroy(sqlite_xml_core *core) {
    if (core->processor == NULL) {
        return;
    }
    sxml_item_heap_clear_raised_error(core->heap);
    sxml_output_buffer_destroy(core->output);
    sxml_processor_destroy(core->processor);
    *core = (sqlite_xml_core){0};
}

/* Starts an operation: forgets the last error and the text it kept. */
static void sqlite_xml_begin(sqlite_xml_core *core) {
    sxml_item_heap_clear_raised_error(core->heap);
    memset(&core->error, 0, sizeof core->error);
}

/* The error code's part of core's error record, empty for a status that
   fills no record (out of memory, a limit). */
static sxml_error_code sqlite_xml_error_code(const sqlite_xml_core *core, sxml_status status) {
    return sxml_status_has_error_record(status) ? core->error.code : (sxml_error_code){0};
}

/* Reports the failure status of core's last operation: its code and
   description, or the status's name when there is no description. */
static void sqlite_xml_fail(sqlite3_context *context, const sqlite_xml_core *core, sxml_status status) {
    const sxml_error_code code = sqlite_xml_error_code(core, status);
    const sxml_byte_view description = core->error.diagnostic.description;
    char *message = NULL;
    if (description.byte_count == 0) {
        const sxml_byte_view name = sxml_status_name(status);
        message = sqlite3_mprintf("sxml: %.*s", (int)name.byte_count, name.bytes);
    } else {
        message = sqlite3_mprintf("sxml: %.*s %.*s: %.*s", (int)code.namespace_prefix.byte_count,
                                  code.namespace_prefix.bytes, (int)code.local_name.byte_count,
                                  code.local_name.bytes, (int)description.byte_count, description.bytes);
    }
    sqlite3_result_error(context, message, -1);
    sqlite3_free(message);
}

/* Parses XML text into a new document, written owned to *document. */
static sxml_status sqlite_xml_parse(sqlite_xml_core *core, sxml_byte_view input, sxml_sequence *document) {
    sqlite_xml_begin(core);
    sxml_item node = {0};
    sxml_status status = sxml_processor_parse_document(
        core->processor, &(sxml_xml_parse_request){.input = input, .diagnostic = &core->error.diagnostic}, &node);
    if (status == SXML_STATUS_OK) {
        *document = sxml_sequence_from_item(node);
    }
    return status;
}

/* An EXI stream to decode, and what it is read with when its header
   carries no options: a schema (NULL for none) and an alignment. */
typedef struct sqlite_xml_exi_input {
    sxml_byte_view bytes;
    const sxml_schema *schema;
    uint32_t alignment;
} sqlite_xml_exi_input;

/* Decodes an EXI stream into a new document, written owned to *document. */
static sxml_status sqlite_xml_parse_exi(sqlite_xml_core *core, const sqlite_xml_exi_input *input,
                                        sxml_sequence *document) {
    sqlite_xml_begin(core);
    const sxml_exi_options options = {.alignment = (sxml_exi_alignment)input->alignment};
    sxml_item node = {0};
    sxml_status status = sxml_processor_parse_exi_document(
        core->processor,
        &(sxml_exi_decode_request){.input = input->bytes,
                                   .options = &options,
                                   .schema = input->schema,
                                   .diagnostic = &core->error.diagnostic},
        &node);
    if (status == SXML_STATUS_OK) {
        *document = sxml_sequence_from_item(node);
    }
    return status;
}

/* Opens an XDMB blob in place as a document, written owned to *document;
   request gives the bytes (which must outlive it) and the schema, core
   the rest. */
static sxml_status sqlite_xml_open_xdmb(const sqlite_xml_core *core, xdmb_open_request request,
                                        sxml_sequence *document) {
    request.item_heap = core->heap;
    request.allocator = core->allocator;
    request.type_registry = sxml_processor_get_type_registry(core->processor);
    sxml_tree *tree = NULL;
    sxml_status status = xdmb_open(&request, &tree);
    if (status == SXML_STATUS_OK) {
        sxml_item item = sxml_node_item_make((sxml_node_reference){.tree = tree, .node_index = {0}});
        sxml_tree_release(tree); /* the item holds it now */
        *document = sxml_sequence_from_item(item);
    }
    return status;
}

/* Serializes value with parameters into core's output buffer. */
static sxml_status sqlite_xml_serialize(sqlite_xml_core *core, sxml_sequence value,
                                        sxml_serialization_parameters parameters) {
    sqlite_xml_begin(core);
    sxml_output_buffer_clear(core->output);
    return sxml_serialize_sequence(
        core->heap,
        &(sxml_serialization_request){
            .value = value, .serialization_parameters = parameters, .error_record = &core->error},
        sxml_output_buffer_as_output_stream(core->output));
}

/* XQuery text to compile, and its static base URI (empty for none). */
typedef struct sqlite_xml_query_source {
    sxml_byte_view text;
    sxml_byte_view static_base_uri;
} sqlite_xml_query_source;

static sxml_status sqlite_xml_compile_query(sqlite_xml_core *core, const sqlite_xml_query_source *source,
                                            sxml_xquery_query **query) {
    sqlite_xml_begin(core);
    return sxml_xquery_query_create(
        core->allocator,
        &(sxml_xquery_query_configuration){.processor = core->processor,
                                           .expression_text = source->text,
                                           .source_name = SXML_BYTE_VIEW_FROM_LITERAL("query"),
                                           .static_context = {.static_base_uri = source->static_base_uri},
                                           .error_record = &core->error},
        query);
}

/* A query to evaluate, and its context value (none when context is
   NULL). */
typedef struct sqlite_xml_query_call {
    const sxml_xquery_query *query;
    const sxml_sequence *context;
} sqlite_xml_query_call;

/* Evaluates call's query; the result written owned to *result. */
static sxml_status sqlite_xml_evaluate_query(sqlite_xml_core *core, const sqlite_xml_query_call *call,
                                             sxml_sequence *result) {
    sqlite_xml_begin(core);
    return sxml_xquery_query_evaluate(
        call->query,
        &(sxml_xquery_evaluation_request){
            .dynamic_context = {.has_context_value = call->context != NULL,
                                .context_value = call->context != NULL ? *call->context : sxml_sequence_empty()},
            .error_record = &core->error},
        result);
}

/* Compiles one XSD schema document, given as text, into *schema. */
static sxml_status sqlite_xml_compile_schema(sqlite_xml_core *core, sqlite3_value *text, sxml_schema **schema) {
    sqlite_xml_begin(core);
    const sxml_schema_document document = {
        .document_source = SXML_SCHEMA_DOCUMENT_SOURCE_TEXT,
        .document_text = {sqlite3_value_text(text), (size_t)sqlite3_value_bytes(text)}};
    return sxml_schema_create(
        core->allocator,
        &(sxml_schema_configuration){.processor = core->processor,
                                     .schema_documents = {.schema_documents = &document, .schema_document_count = 1},
                                     .error_record = &core->error},
        schema);
}

/* Replaces *document by its copy validated (strict) with schema; leaves
   it when it is not valid. */
static sxml_status sqlite_xml_validate(sqlite_xml_core *core, const sxml_schema *schema, sxml_sequence *document) {
    sqlite_xml_begin(core);
    sxml_item node = {0};
    sxml_item validated = {0};
    sxml_status status = sxml_sequence_get_item(*document, (sxml_item_request){0}, &node);
    if (status == SXML_STATUS_OK) {
        status = sxml_schema_validate_node(
            schema,
            &(sxml_schema_validation_request){
                .node = node, .validation_mode = SXML_VALIDATION_MODE_STRICT, .error_record = &core->error},
            &validated);
    }
    if (status == SXML_STATUS_OK) {
        sxml_sequence_release(*document);
        *document = sxml_sequence_from_item(validated);
    }
    return status;
}

/* Whether bytes are an EXI stream: the cookie "$EXI", or the
   distinguishing bits 10 (EXI 1.0, 5.1 and 5.2). XDMB starts with 'X'
   (01011000) and XML text with '<' or white space, so neither is one. */
static int sqlite_xml_is_exi(sxml_byte_view bytes) {
    if (bytes.byte_count >= 4 && memcmp(bytes.bytes, "$EXI", 4) == 0) {
        return 1;
    }
    return bytes.byte_count > 0 && (bytes.bytes[0] & 0xC0U) == 0x80U;
}

/* An XDMB blob opened in place as a document node, written owned to
   *document, which reads bytes: they must outlive it. 0 with the error
   set. */
static int sqlite_xml_open_blob(sqlite3_context *context, sxml_byte_view bytes, sxml_sequence *document) {
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    if (sqlite_xml_open_xdmb(&connection->core, (xdmb_open_request){.bytes = bytes, .schema = connection->schema},
                             document) != SXML_STATUS_OK) {
        sqlite3_result_error(context, "sxml: not a valid XDMB blob", -1);
        return 0;
    }
    return 1;
}

/* The document node of argument, written owned to *document: an XDMB blob
   opened in place (valid for this call: SQLite keeps the bytes until the
   function returns), else XML text parsed. 0 with the error set. */
static int sqlite_xml_document(sqlite3_context *context, sqlite3_value *argument, sxml_sequence *document) {
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    sxml_byte_view bytes = {sqlite3_value_blob(argument), (size_t)sqlite3_value_bytes(argument)};
    if (sqlite3_value_type(argument) == SQLITE_BLOB && xdmb_is_encoded(bytes)) {
        return sqlite_xml_open_blob(context, bytes, document);
    }
    sxml_status status = SXML_STATUS_OK;
    if (sqlite3_value_type(argument) == SQLITE_BLOB && sqlite_xml_is_exi(bytes)) {
        /* EXI (EXI 1.0, 5): decoded into a tree for each call, its options
           read from its header. */
        sqlite_xml_exi_input input = {.bytes = bytes};
        size_t header = bytes.byte_count >= 4 && memcmp(bytes.bytes, "$EXI", 4) == 0 ? 4 : 0;
        int has_options = header < bytes.byte_count && (bytes.bytes[header] & 0x20U) != 0;
        if (!has_options) {
            /* no options in the header: the connection's (xml_exi_schema) */
            input.schema = connection->exi_schema;
            input.alignment = connection->exi_alignment;
        }
        status = sqlite_xml_parse_exi(&connection->core, &input, document);
    } else {
        bytes.bytes = sqlite3_value_text(argument);
        bytes.byte_count = (size_t)sqlite3_value_bytes(argument);
        status = sqlite_xml_parse(&connection->core, bytes, document);
    }
    if (status != SXML_STATUS_OK) {
        sqlite_xml_fail(context, &connection->core, status);
        return 0;
    }
    return 1;
}

/* ------------------------------------------------- xmlb(doc), xml(doc) */

/* xmlb(doc [, options]): options a text naming 'validate' (validate with
   the connection's schema, xml_schema, and keep the type annotations) and
   'locations' (keep the nodes' source locations). */
static void sqlite_xml_xmlb(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    if (sqlite3_value_type(arguments[0]) == SQLITE_NULL) {
        return;
    }
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    const char *options = argument_count > 1 ? (const char *)sqlite3_value_text(arguments[1]) : NULL;
    int validates = options != NULL && strstr(options, "validate") != NULL;
    int keeps_locations = options != NULL && strstr(options, "locations") != NULL;
    sxml_sequence document = {0};
    if (!sqlite_xml_document(context, arguments[0], &document)) {
        return;
    }
    if (validates) {
        if (connection->schema == NULL) {
            sqlite3_result_error(context, "sxml: xmlb(doc, 'validate') needs xml_schema(xsd) first", -1);
            sxml_sequence_release(document);
            return;
        }
        if (sqlite_xml_validate(&connection->core, connection->schema, &document) != SXML_STATUS_OK) {
            sxml_sequence_release(document);
            sqlite3_result_error(context, "sxml: the document is not valid", -1);
            return;
        }
    }
    sxml_item item = {0};
    sxml_node_reference node = {0};
    xdmb_bytes encoded = {0};
    sxml_status status = sxml_sequence_get_item(document, (sxml_item_request){0}, &item);
    if (status == SXML_STATUS_OK) {
        status = sxml_item_get_node(item, &node);
    }
    if (status == SXML_STATUS_OK) {
        xdmb_encode_request request = {
            .tree = node.tree,
            .type_registry = sxml_processor_get_type_registry(connection->core.processor),
            .schema = connection->schema,
            .keeps_locations = keeps_locations};
        status = xdmb_encode(&request, &encoded);
        connection->approximate_type_count = request.approximate_type_count;
    }
    if (status == SXML_STATUS_OK) {
        sqlite3_result_blob64(context, encoded.bytes, encoded.byte_count, SQLITE_TRANSIENT);
        xdmb_free(&encoded);
    } else {
        sqlite3_result_error(context, "sxml: cannot encode", -1);
    }
    sxml_sequence_release(document);
}

/* xml_exi(doc, alignment): the EXI stream of doc, with its options in the
   header so that every other function reads it without being told them.
   alignment: 0 bit-packed, 1 byte-alignment, 2 pre-compression, 3
   compression (sxml_exi_alignment). */
static void sqlite_xml_exi(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    if (sqlite3_value_type(arguments[0]) == SQLITE_NULL) {
        return;
    }
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    sqlite_xml_core *core = &connection->core;
    sxml_sequence document = {0};
    if (!sqlite_xml_document(context, arguments[0], &document)) {
        return;
    }
    sxml_exi_options options = {0};
    sxml_exi_encode_request request = {.options = &options, .diagnostic = &core->error.diagnostic};
    options.alignment = (sxml_exi_alignment)(argument_count > 1 ? (uint32_t)sqlite3_value_int(arguments[1]) : 0);
    if (argument_count > 2 && sqlite3_value_int(arguments[2]) != 0) {
        /* full fidelity: what XDMB keeps (comments, PIs, prefixes) */
        options.fidelity.preserves_comments = true;
        options.fidelity.preserves_processing_instructions = true;
        options.fidelity.preserves_prefixes = true;
    }
    if (argument_count > 3 && sqlite3_value_int(arguments[3]) != 0) {
        /* schema-informed with the connection's schema; its options stay
           out of the header (xml_exi_schema names them for decoding) */
        request.schema = connection->exi_schema;
    } else {
        request.header_options.includes_options = true;
    }
    sqlite_xml_begin(core);
    sxml_output_buffer_clear(core->output);
    sxml_item item = {0};
    sxml_exi_encoder *encoder = NULL;
    sxml_status status = sxml_sequence_get_item(document, (sxml_item_request){.error_record = &core->error}, &item);
    if (status == SXML_STATUS_OK) {
        status = sxml_item_get_node(item, &request.root);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_exi_encoder_create(core->allocator, &(sxml_exi_encoder_configuration){.allocator = core->allocator},
                                         &encoder);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_exi_encoder_encode(encoder, &request, sxml_output_buffer_as_output_stream(core->output));
    }
    sxml_exi_encoder_destroy(encoder);
    if (status == SXML_STATUS_OK) {
        const sxml_byte_view output = sxml_output_buffer_get_bytes(core->output);
        sqlite3_result_blob64(context, output.bytes, output.byte_count, SQLITE_TRANSIENT);
    } else {
        sqlite_xml_fail(context, core, status);
    }
    sxml_sequence_release(document);
}

/* xml_exi_schema(xsd, alignment): the schema (XSD text) and alignment of
   EXI streams written by xml_exi(doc, alignment, full, 1) and read without
   options in their header. Returns 1. */
static void sqlite_xml_exi_schema(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    (void)argument_count;
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    sxml_schema *schema = NULL;
    sxml_status status = sqlite_xml_compile_schema(&connection->core, arguments[0], &schema);
    if (status != SXML_STATUS_OK) {
        sqlite_xml_fail(context, &connection->core, status);
        return;
    }
    sxml_schema_destroy(connection->exi_schema);
    connection->exi_schema = schema;
    connection->exi_alignment = (uint32_t)sqlite3_value_int(arguments[1]);
    sqlite3_result_int(context, 1);
}

/* xml_schema(xsd): compiles the schema xmlb(doc, 'validate') uses and
   typed blobs are opened with. Returns 1. */
static void sqlite_xml_schema(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    (void)argument_count;
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    sxml_schema *schema = NULL;
    sxml_status status = sqlite_xml_compile_schema(&connection->core, arguments[0], &schema);
    if (status != SXML_STATUS_OK) {
        sqlite_xml_fail(context, &connection->core, status);
        return;
    }
    sxml_schema_destroy(connection->schema);
    connection->schema = schema;
    sqlite3_result_int(context, 1);
}

/* xmlb_approximate(): how many type annotations the last xmlb wrote as a
   named base type (an anonymous type of a local declaration). */
static void sqlite_xml_approximate(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    (void)argument_count, (void)arguments;
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    sqlite3_result_int64(context, (sqlite3_int64)connection->approximate_type_count);
}

/* Whether value is several nodes that are all content (no attribute or
   namespace nodes). */
static int sqlite_xml_is_content(sxml_sequence value, uint64_t count) {
    if (count < 2) {
        return 0;
    }
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(value);
    for (;;) {
        sxml_iteration_step step = {0};
        if (sxml_sequence_iterator_next(&iterator, NULL, &step) != SXML_STATUS_OK) {
            return 0;
        }
        if (!step.has_item) {
            return 1;
        }
        sxml_node_reference node = {0};
        sxml_node_description description = {0};
        if (sxml_item_get_kind(step.item) != SXML_ITEM_KIND_NODE || sxml_item_get_node(step.item, &node) != SXML_STATUS_OK ||
            node.namespace_number != 0 || sxml_node_describe(node, &description) != SXML_STATUS_OK ||
            description.node_kind == SXML_NODE_KIND_ATTRIBUTE) {
            return 0;
        }
    }
}

/* Writes value to the result: one atomic item as an SQL value, else
   serialized by the adaptive method, or, for a sequence of several nodes,
   none of them an attribute or a namespace, by the xml method, as
   fn:serialize with map { 'method': 'xml' } does, so that the nodes are
   written one after the other with no separator (the adaptive method puts
   a newline between items), and the text is XML content again (xmlagg). */
static void sqlite_xml_result(sqlite3_context *context, sqlite_xml_connection *connection, sxml_sequence value) {
    sqlite_xml_core *core = &connection->core;
    uint64_t count = 0;
    if (sxml_sequence_count(value, NULL, &count) != SXML_STATUS_OK) {
        sqlite3_result_error(context, "sxml: cannot count the result", -1);
        return;
    }
    if (count == 0) {
        sqlite3_result_null(context);
        return;
    }
    sxml_item item = {0};
    if (count == 1 && sxml_sequence_get_item(value, (sxml_item_request){0}, &item) == SXML_STATUS_OK &&
        sxml_item_get_kind(item) == SXML_ITEM_KIND_ATOMIC) {
        sxml_atomic_datum datum = {0};
        if (sxml_atomic_item_get_datum(item, &datum) == SXML_STATUS_OK) {
            switch (datum.datum_kind) {
            case SXML_DATUM_KIND_BOOLEAN:
                sqlite3_result_int(context, datum.datum_details.boolean);
                return;
            case SXML_DATUM_KIND_INTEGER:
                sqlite3_result_int64(context, datum.datum_details.integer);
                return;
            case SXML_DATUM_KIND_DOUBLE:
            case SXML_DATUM_KIND_FLOAT:
                sqlite3_result_double(context, datum.datum_details.double_number);
                return;
            case SXML_DATUM_KIND_STRING:
                sqlite3_result_text64(context, (const char *)datum.datum_details.string.utf8.bytes,
                                      datum.datum_details.string.utf8.byte_count, SQLITE_TRANSIENT, SQLITE_UTF8);
                return;
            default:
                break;
            }
        }
    }
    const sxml_serialization_parameters parameters = {
        .serialization_method = sqlite_xml_is_content(value, count) ? SXML_SERIALIZATION_METHOD_XML
                                                                    : SXML_SERIALIZATION_METHOD_ADAPTIVE};
    sxml_status status = sqlite_xml_serialize(core, value, parameters);
    if (status != SXML_STATUS_OK) {
        sqlite_xml_fail(context, core, status);
        return;
    }
    const sxml_byte_view output = sxml_output_buffer_get_bytes(core->output);
    sqlite3_result_text64(context, (const char *)output.bytes, output.byte_count, SQLITE_TRANSIENT, SQLITE_UTF8);
}

static void sqlite_xml_xml(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    (void)argument_count;
    if (sqlite3_value_type(arguments[0]) == SQLITE_NULL) {
        return;
    }
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    sxml_sequence document = {0};
    if (!sqlite_xml_document(context, arguments[0], &document)) {
        return;
    }
    sqlite_xml_result(context, connection, document);
    sxml_sequence_release(document);
}

/* ---------------------------------------- xml_xpath, xml_exists, query */

typedef enum sqlite_xml_mode {
    SQLITE_XML_MODE_XPATH,
    SQLITE_XML_MODE_EXISTS,
    /* ->>: the expression's result atomized, data((EXPR)). */
    SQLITE_XML_MODE_ATOMIZE,
} sqlite_xml_mode;

static void sqlite_xml_destroy_expression(void *expression) {
    sxml_xpath_expression_destroy(expression);
}

static void sqlite_xml_destroy_query(void *query) {
    sxml_xquery_query_destroy(query);
}

static sxml_xpath_expression *sqlite_xml_expression(sqlite3_context *context, sqlite_xml_mode mode,
                                                    sqlite3_value *argument) {
    sqlite_xml_core *core = &((sqlite_xml_connection *)sqlite3_user_data(context))->core;
    sxml_xpath_expression *expression = sqlite3_get_auxdata(context, 1);
    if (expression != NULL) {
        return expression;
    }
    const char *text = (const char *)sqlite3_value_text(argument);
    if (text == NULL) {
        return NULL;
    }
    char *wrapped = mode == SQLITE_XML_MODE_EXISTS    ? sqlite3_mprintf("boolean((%s\n))", text)
                    : mode == SQLITE_XML_MODE_ATOMIZE ? sqlite3_mprintf("data((%s\n))", text)
                                                      : sqlite3_mprintf("%s", text);
    if (wrapped == NULL) {
        sqlite3_result_error_nomem(context);
        return NULL;
    }
    sqlite_xml_begin(core);
    sxml_status status = sxml_xpath_expression_create(
        core->allocator,
        &(sxml_xpath_expression_configuration){.processor = core->processor,
                                               .expression_text = {(const uint8_t *)wrapped, strlen(wrapped)},
                                               .source_name = SXML_BYTE_VIEW_FROM_LITERAL("expression"),
                                               .error_record = &core->error},
        &expression);
    sqlite3_free(wrapped);
    if (status != SXML_STATUS_OK) {
        sqlite_xml_fail(context, core, status);
        return NULL;
    }
    sqlite3_set_auxdata(context, 1, expression, sqlite_xml_destroy_expression);
    /* set_auxdata may have destroyed it already (out of memory). */
    return sqlite3_get_auxdata(context, 1);
}

static void sqlite_xml_evaluate(sqlite3_context *context, sqlite3_value **arguments, sqlite_xml_mode mode) {
    if (sqlite3_value_type(arguments[0]) == SQLITE_NULL || sqlite3_value_type(arguments[1]) == SQLITE_NULL) {
        return;
    }
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    sqlite_xml_core *core = &connection->core;
    sxml_xpath_expression *expression = sqlite_xml_expression(context, mode, arguments[1]);
    if (expression == NULL) {
        return;
    }
    sxml_sequence document = {0};
    if (!sqlite_xml_document(context, arguments[0], &document)) {
        return;
    }
    sqlite_xml_begin(core);
    sxml_sequence result = {0};
    sxml_status status = sxml_xpath_expression_evaluate(
        expression,
        &(sxml_xpath_evaluation_request){.dynamic_context = {.has_context_value = true, .context_value = document},
                                         .error_record = &core->error},
        &result);
    if (status != SXML_STATUS_OK) {
        sqlite_xml_fail(context, core, status);
    } else {
        sqlite_xml_result(context, connection, result);
        sxml_sequence_release(result);
    }
    sxml_sequence_release(document);
}



/* ------------------------------------------------- xmlfiles: the files */

/*
 * CREATE VIRTUAL TABLE docs USING xmlfiles: the files a query may read,
 * kept as FTS5 keeps its own: in a shadow table, docs_content(uri,
 * content, media_type), which the module owns (xShadowName), so that a
 * database in defensive mode refuses SQL that writes it directly. The
 * virtual table is the way in: SELECT, INSERT, UPDATE, DELETE on docs.
 * content is stored as given: XML text, XDMB, EXI, or any text or bytes.
 * xmlquery(query, doc, 'docs') resolves fn:doc, fn:unparsed-text, module
 * and schema imports against docs' rows, by uri.
 */

/* Whether the xmlfiles table named by argument exists; sets it as the
   table the coming evaluation reads. */
static int sqlite_xml_use_files(sqlite3_context *context, sqlite_xml_connection *connection,
                                sqlite3_value *argument) {
    const char *name = (const char *)sqlite3_value_text(argument);
    char *sql = name ? sqlite3_mprintf("select 1 from \"%w_content\" limit 0", name) : NULL;
    sqlite3_stmt *statement = NULL;
    int result = sql ? sqlite3_prepare_v2(connection->database, sql, -1, &statement, NULL) : SQLITE_MISUSE;
    sqlite3_finalize(statement);
    sqlite3_free(sql);
    if (result != SQLITE_OK) {
        char *message = sqlite3_mprintf("sxml: no xmlfiles table named %s", name ? name : "NULL");
        sqlite3_result_error(context, message, -1);
        sqlite3_free(message);
        return SQLITE_ERROR;
    }
    connection->files_table = sqlite3_mprintf("%s", name);
    return connection->files_table ? SQLITE_OK : SQLITE_NOMEM;
}

/* A row's content as XML text when it is XDMB or EXI, through the helper
   processor, written to *text: the helper's output, valid until its next
   operation. 0 with nothing written when it is neither, or cannot be
   read. */
static int sqlite_xml_row_as_text(sqlite_xml_connection *connection, sxml_byte_view bytes, sxml_byte_view *text) {
    int is_xdmb = xdmb_is_encoded(bytes), is_exi = !is_xdmb && sqlite_xml_is_exi(bytes);
    if (!is_xdmb && !is_exi) {
        return 0;
    }
    sqlite_xml_core *helper = &connection->helper;
    if (helper->processor == NULL &&
        sqlite_xml_core_create(helper, (sxml_resource_resolver){0}, SXML_SOURCE_LOCATION_POLICY_AUTOMATIC) !=
            SXML_STATUS_OK) {
        return 0;
    }
    sxml_sequence value = {0};
    sxml_status status = is_xdmb ? sqlite_xml_open_xdmb(helper, (xdmb_open_request){.bytes = bytes}, &value)
                                 : sqlite_xml_parse_exi(helper, &(sqlite_xml_exi_input){.bytes = bytes}, &value);
    if (status != SXML_STATUS_OK) {
        return 0;
    }
    status = sqlite_xml_serialize(
        helper, value, (sxml_serialization_parameters){.serialization_method = SXML_SERIALIZATION_METHOD_ADAPTIVE});
    sxml_sequence_release(value);
    if (status != SXML_STATUS_OK) {
        return 0;
    }
    *text = sxml_output_buffer_get_bytes(helper->output);
    return 1;
}

/* The resolver of the connection's processor: a row of the xmlfiles table
   the running query names, by its uri (the reference as written, else the
   absolute URI), copied with malloc (released by sqlite_xml_release).
   Reads the database while the calling statement runs, which SQLite
   allows; it writes nothing. */
static sxml_status sqlite_xml_resolve(void *state, const sxml_resource_request *request, sxml_resource *resource) {
    sqlite_xml_connection *connection = state;
    resource->resource_form = SXML_RESOURCE_FORM_NONE;
    if (connection->files_table == NULL) {
        resource->description = SXML_BYTE_VIEW_FROM_LITERAL("The resolver has no such resource");
        return SXML_STATUS_OK;
    }
    char *sql = sqlite3_mprintf("select content from \"%w_content\" where uri = ?1", connection->files_table);
    sqlite3_stmt *statement = NULL;
    if (sql == NULL || sqlite3_prepare_v2(connection->database, sql, -1, &statement, NULL) != SQLITE_OK) {
        sqlite3_free(sql);
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    sqlite3_free(sql);
    static const char base[] = "xmlfiles:/";
    sxml_byte_view below = {0};
    if (request->absolute_uri.byte_count > sizeof base - 1 &&
        memcmp(request->absolute_uri.bytes, base, sizeof base - 1) == 0) {
        below = (sxml_byte_view){request->absolute_uri.bytes + sizeof base - 1,
                                 request->absolute_uri.byte_count - (sizeof base - 1)};
    }
    const sxml_byte_view uris[2] = {below, request->uri_reference};
    sxml_status status = SXML_STATUS_OK;
    for (int attempt = 0; attempt < 2 && resource->resource_form == SXML_RESOURCE_FORM_NONE; attempt++) {
        if (uris[attempt].byte_count == 0) {
            continue;
        }
        sqlite3_bind_text64(statement, 1, (const char *)uris[attempt].bytes, uris[attempt].byte_count,
                            SQLITE_STATIC, SQLITE_UTF8);
        if (sqlite3_step(statement) == SQLITE_ROW) {
            sxml_byte_view bytes = {sqlite3_column_blob(statement, 0), (size_t)sqlite3_column_bytes(statement, 0)};
            sqlite_xml_row_as_text(connection, bytes, &bytes);
            void *copy = malloc(bytes.byte_count ? bytes.byte_count : 1);
            if (copy == NULL) {
                status = SXML_STATUS_OUT_OF_MEMORY;
                break;
            }
            memcpy(copy, bytes.bytes, bytes.byte_count);
            resource->resource_form = SXML_RESOURCE_FORM_BYTES;
            resource->content = (sxml_byte_view){copy, bytes.byte_count};
        }
        sqlite3_reset(statement);
    }
    sqlite3_finalize(statement);
    if (status == SXML_STATUS_OK && resource->resource_form == SXML_RESOURCE_FORM_NONE) {
        resource->description = SXML_BYTE_VIEW_FROM_LITERAL("The resolver has no such resource");
    }
    return status;
}

static void sqlite_xml_release(void *state, const sxml_resource *resource) {
    (void)state;
    if (resource->resource_form == SXML_RESOURCE_FORM_BYTES) {
        free((void *)resource->content.bytes);
    }
}

static const sxml_resource_resolver_operations sqlite_xml_resolver = {.resolve = sqlite_xml_resolve,
                                                                      .release = sqlite_xml_release};

/* The virtual table: its schema is the shadow table's, minus nothing. */
typedef struct sqlite_xml_files {
    sqlite3_vtab base;
    sqlite3 *database;
    char *schema_name;
    char *table_name;
} sqlite_xml_files;

typedef struct sqlite_xml_files_cursor {
    sqlite3_vtab_cursor base;
    sqlite3_stmt *statement;
    int at_end;
} sqlite_xml_files_cursor;

static int sqlite_xml_files_connect_or_create(sqlite3 *database, void *auxiliary, int argument_count,
                                              const char *const *arguments, sqlite3_vtab **table, char **error,
                                              int creates) {
    (void)auxiliary;
    if (argument_count != 3) {
        *error = sqlite3_mprintf("xmlfiles takes no arguments");
        return SQLITE_ERROR;
    }
    if (creates) {
        char *sql = sqlite3_mprintf(
            "create table \"%w\".\"%w_content\"(uri text primary key, content blob not null, media_type text)",
            arguments[1], arguments[2]);
        int result = sql ? sqlite3_exec(database, sql, NULL, NULL, error) : SQLITE_NOMEM;
        sqlite3_free(sql);
        if (result != SQLITE_OK) {
            return result;
        }
    }
    int result = sqlite3_declare_vtab(database, "create table x(uri text, content blob, media_type text)");
    if (result != SQLITE_OK) {
        return result;
    }
    sqlite_xml_files *files = sqlite3_malloc(sizeof *files);
    if (files == NULL) {
        return SQLITE_NOMEM;
    }
    memset(files, 0, sizeof *files);
    files->database = database;
    files->schema_name = sqlite3_mprintf("%s", arguments[1]);
    files->table_name = sqlite3_mprintf("%s", arguments[2]);
    *table = &files->base;
    return SQLITE_OK;
}

static int sqlite_xml_files_create(sqlite3 *database, void *auxiliary, int argument_count,
                                   const char *const *arguments, sqlite3_vtab **table, char **error) {
    return sqlite_xml_files_connect_or_create(database, auxiliary, argument_count, arguments, table, error, 1);
}

static int sqlite_xml_files_connect(sqlite3 *database, void *auxiliary, int argument_count,
                                    const char *const *arguments, sqlite3_vtab **table, char **error) {
    return sqlite_xml_files_connect_or_create(database, auxiliary, argument_count, arguments, table, error, 0);
}

static int sqlite_xml_files_disconnect(sqlite3_vtab *table) {
    sqlite_xml_files *files = (sqlite_xml_files *)table;
    sqlite3_free(files->schema_name);
    sqlite3_free(files->table_name);
    sqlite3_free(files);
    return SQLITE_OK;
}

static int sqlite_xml_files_destroy(sqlite3_vtab *table) {
    sqlite_xml_files *files = (sqlite_xml_files *)table;
    char *sql = sqlite3_mprintf("drop table \"%w\".\"%w_content\"", files->schema_name, files->table_name);
    int result = sql ? sqlite3_exec(files->database, sql, NULL, NULL, NULL) : SQLITE_NOMEM;
    sqlite3_free(sql);
    if (result == SQLITE_OK) {
        sqlite_xml_files_disconnect(table);
    }
    return result;
}

/* uri = ? is a lookup by the shadow table's primary key; anything else
   a scan. */
static int sqlite_xml_files_best_index(sqlite3_vtab *table, sqlite3_index_info *info) {
    (void)table;
    info->idxNum = 0;
    info->estimatedCost = 1000000;
    for (int index = 0; index < info->nConstraint; index++) {
        const struct sqlite3_index_constraint *constraint = &info->aConstraint[index];
        if (constraint->usable && constraint->iColumn == 0 && constraint->op == SQLITE_INDEX_CONSTRAINT_EQ) {
            info->idxNum = 1;
            info->aConstraintUsage[index].argvIndex = 1;
            info->aConstraintUsage[index].omit = 1;
            info->estimatedCost = 1;
            info->estimatedRows = 1;
            info->idxFlags = SQLITE_INDEX_SCAN_UNIQUE;
            break;
        }
    }
    return SQLITE_OK;
}

static int sqlite_xml_files_open(sqlite3_vtab *table, sqlite3_vtab_cursor **cursor) {
    (void)table;
    sqlite_xml_files_cursor *files_cursor = sqlite3_malloc(sizeof *files_cursor);
    if (files_cursor == NULL) {
        return SQLITE_NOMEM;
    }
    memset(files_cursor, 0, sizeof *files_cursor);
    *cursor = &files_cursor->base;
    return SQLITE_OK;
}

static int sqlite_xml_files_close(sqlite3_vtab_cursor *cursor) {
    sqlite_xml_files_cursor *files_cursor = (sqlite_xml_files_cursor *)cursor;
    sqlite3_finalize(files_cursor->statement);
    sqlite3_free(files_cursor);
    return SQLITE_OK;
}

static int sqlite_xml_files_next(sqlite3_vtab_cursor *cursor) {
    sqlite_xml_files_cursor *files_cursor = (sqlite_xml_files_cursor *)cursor;
    int result = sqlite3_step(files_cursor->statement);
    files_cursor->at_end = result != SQLITE_ROW;
    return result == SQLITE_ROW || result == SQLITE_DONE ? SQLITE_OK : result;
}

static int sqlite_xml_files_filter(sqlite3_vtab_cursor *cursor, int index_number, const char *index_text,
                                   int argument_count, sqlite3_value **arguments) {
    (void)index_text, (void)argument_count;
    sqlite_xml_files_cursor *files_cursor = (sqlite_xml_files_cursor *)cursor;
    sqlite_xml_files *files = (sqlite_xml_files *)cursor->pVtab;
    sqlite3_finalize(files_cursor->statement);
    files_cursor->statement = NULL;
    char *sql = sqlite3_mprintf("select rowid, uri, content, media_type from \"%w\".\"%w_content\"%s",
                                files->schema_name, files->table_name, index_number == 1 ? " where uri = ?1" : "");
    int result = sql ? sqlite3_prepare_v2(files->database, sql, -1, &files_cursor->statement, NULL) : SQLITE_NOMEM;
    sqlite3_free(sql);
    if (result != SQLITE_OK) {
        return result;
    }
    if (index_number == 1) {
        sqlite3_bind_value(files_cursor->statement, 1, arguments[0]);
    }
    return sqlite_xml_files_next(cursor);
}

static int sqlite_xml_files_eof(sqlite3_vtab_cursor *cursor) {
    return ((sqlite_xml_files_cursor *)cursor)->at_end;
}

static int sqlite_xml_files_column(sqlite3_vtab_cursor *cursor, sqlite3_context *context, int column) {
    sqlite3_result_value(context, sqlite3_column_value(((sqlite_xml_files_cursor *)cursor)->statement, column + 1));
    return SQLITE_OK;
}

static int sqlite_xml_files_rowid(sqlite3_vtab_cursor *cursor, sqlite3_int64 *rowid) {
    *rowid = sqlite3_column_int64(((sqlite_xml_files_cursor *)cursor)->statement, 0);
    return SQLITE_OK;
}

/* INSERT, UPDATE and DELETE on the virtual table, applied to the shadow
   table. */
static int sqlite_xml_files_update(sqlite3_vtab *table, int argument_count, sqlite3_value **arguments,
                                   sqlite3_int64 *rowid) {
    sqlite_xml_files *files = (sqlite_xml_files *)table;
    char *sql = NULL;
    if (argument_count == 1) {
        sql = sqlite3_mprintf("delete from \"%w\".\"%w_content\" where rowid = ?1", files->schema_name,
                              files->table_name);
    } else if (sqlite3_value_type(arguments[0]) == SQLITE_NULL) {
        sql = sqlite3_mprintf("insert into \"%w\".\"%w_content\"(rowid, uri, content, media_type) values (?2, ?3, ?4, ?5)",
                              files->schema_name, files->table_name);
    } else {
        sql = sqlite3_mprintf("update \"%w\".\"%w_content\" set rowid = ?2, uri = ?3, content = ?4, media_type = ?5 "
                              "where rowid = ?1",
                              files->schema_name, files->table_name);
    }
    sqlite3_stmt *statement = NULL;
    int result = sql ? sqlite3_prepare_v2(files->database, sql, -1, &statement, NULL) : SQLITE_NOMEM;
    sqlite3_free(sql);
    if (result != SQLITE_OK) {
        return result;
    }
    for (int index = 0; index < argument_count && index < 5; index++) {
        if (!(index == 0 && argument_count > 1 && sqlite3_value_type(arguments[0]) == SQLITE_NULL)) {
            sqlite3_bind_value(statement, index + 1, arguments[index]);
        }
    }
    result = sqlite3_step(statement);
    sqlite3_finalize(statement);
    if (result != SQLITE_DONE) {
        table->zErrMsg = sqlite3_mprintf("%s", sqlite3_errmsg(files->database));
        return result == SQLITE_CONSTRAINT ? SQLITE_CONSTRAINT : SQLITE_ERROR;
    }
    if (argument_count > 1 && sqlite3_value_type(arguments[0]) == SQLITE_NULL) {
        *rowid = sqlite3_last_insert_rowid(files->database);
    }
    return SQLITE_OK;
}

static int sqlite_xml_files_rename(sqlite3_vtab *table, const char *new_name) {
    sqlite_xml_files *files = (sqlite_xml_files *)table;
    char *sql = sqlite3_mprintf("alter table \"%w\".\"%w_content\" rename to \"%w_content\"", files->schema_name,
                                files->table_name, new_name);
    int result = sql ? sqlite3_exec(files->database, sql, NULL, NULL, NULL) : SQLITE_NOMEM;
    sqlite3_free(sql);
    if (result == SQLITE_OK) {
        sqlite3_free(files->table_name);
        files->table_name = sqlite3_mprintf("%s", new_name);
    }
    return result;
}

/* The shadow table is the module's own: SQLite refuses to let ordinary
   SQL write it while the database is in defensive mode. */
static int sqlite_xml_files_shadow_name(const char *suffix) {
    return strcmp(suffix, "content") == 0;
}

static const sqlite3_module sqlite_xml_files_module = {
    .iVersion = 3,
    .xCreate = sqlite_xml_files_create,
    .xConnect = sqlite_xml_files_connect,
    .xBestIndex = sqlite_xml_files_best_index,
    .xDisconnect = sqlite_xml_files_disconnect,
    .xDestroy = sqlite_xml_files_destroy,
    .xOpen = sqlite_xml_files_open,
    .xClose = sqlite_xml_files_close,
    .xFilter = sqlite_xml_files_filter,
    .xNext = sqlite_xml_files_next,
    .xEof = sqlite_xml_files_eof,
    .xColumn = sqlite_xml_files_column,
    .xRowid = sqlite_xml_files_rowid,
    .xUpdate = sqlite_xml_files_update,
    .xRename = sqlite_xml_files_rename,
    .xShadowName = sqlite_xml_files_shadow_name,
};

/* ------------------------------------------------- xmltable: rows of items */

/*
 * SELECT * FROM xmltable(row_query, doc [, path1 ... path8]): one row per
 * item of row_query over doc, as SQL/XML's XMLTABLE(row_query PASSING doc
 * COLUMNS c1 ... PATH path1 ...), in the form a table-valued function
 * has: the columns are fixed, so up to eight path columns, c1 to c8, each
 * path evaluated with the row's item as its context. Every row also has
 * its position, value (an atomic item as itself, a node as its string
 * value), xml (the item serialized), name, kind and path. Pure: it reads
 * no files, so it is innocuous.
 */
enum { SQLITE_XML_TABLE_PATHS = 8, SQLITE_XML_TABLE_FIRST_PATH = 6 };
enum {
    SQLITE_XML_TABLE_POSITION, SQLITE_XML_TABLE_VALUE, SQLITE_XML_TABLE_XML, SQLITE_XML_TABLE_NAME,
    SQLITE_XML_TABLE_KIND, SQLITE_XML_TABLE_PATH,
    /* c1..c8 are 6..13; then the hidden arguments */
    SQLITE_XML_TABLE_ROW_QUERY = SQLITE_XML_TABLE_FIRST_PATH + SQLITE_XML_TABLE_PATHS,
    SQLITE_XML_TABLE_DOC,
    SQLITE_XML_TABLE_FIRST_PATH_ARGUMENT,
};

typedef struct sqlite_xml_table {
    sqlite3_vtab base;
    sqlite_xml_connection *connection;
    /* value, name, kind and path of an item: compiled at the first use,
       kept for the table's life. */
    sxml_xquery_query *item_queries[4];
} sqlite_xml_table;

/* The queries a cursor needs once: value, name, kind and path of an item. */
enum { SQLITE_XML_ITEM_VALUE, SQLITE_XML_ITEM_NAME, SQLITE_XML_ITEM_KIND, SQLITE_XML_ITEM_PATH, SQLITE_XML_ITEM_QUERIES };
static const char *const sqlite_xml_item_queries[SQLITE_XML_ITEM_QUERIES] = {
    "if (. instance of node()) then string(.) else .",
    "if (. instance of node()) then name(.) else ()",
    "typeswitch (.) case document-node() return 'document' case element() return 'element' "
    "case attribute() return 'attribute' case text() return 'text' case comment() return 'comment' "
    "case processing-instruction() return 'processing-instruction' case namespace-node() return 'namespace' "
    "case map(*) return 'map' case array(*) return 'array' case function(*) return 'function' "
    "default return 'atomic'",
    "if (. instance of node()) then path(.) else ()",
};

typedef struct sqlite_xml_table_cursor {
    sqlite3_vtab_cursor base;
    sxml_sequence items;
    uint64_t item_count;
    uint64_t index;
    /* The row query and the paths, compiled, with their texts: a filter
       with the same texts (each row of a join) reuses them. */
    sxml_xquery_query *row_query;
    char *row_query_text;
    sxml_xquery_query *paths[SQLITE_XML_TABLE_PATHS];
    char *path_texts[SQLITE_XML_TABLE_PATHS];
} sqlite_xml_table_cursor;

static int sqlite_xml_table_connect(sqlite3 *database, void *auxiliary, int argument_count,
                                    const char *const *arguments, sqlite3_vtab **table, char **error) {
    (void)argument_count, (void)arguments, (void)error;
    int result = sqlite3_declare_vtab(
        database,
        "create table x(position integer, value, xml text, name text, kind text, path text, "
        "c1, c2, c3, c4, c5, c6, c7, c8, row_query hidden, doc hidden, "
        "path1 hidden, path2 hidden, path3 hidden, path4 hidden, path5 hidden, path6 hidden, path7 hidden, "
        "path8 hidden)");
    if (result != SQLITE_OK) {
        return result;
    }
    sqlite3_vtab_config(database, SQLITE_VTAB_INNOCUOUS);
    sqlite_xml_table *xml_table = sqlite3_malloc(sizeof *xml_table);
    if (xml_table == NULL) {
        return SQLITE_NOMEM;
    }
    memset(xml_table, 0, sizeof *xml_table);
    xml_table->connection = auxiliary;
    *table = &xml_table->base;
    return SQLITE_OK;
}

static int sqlite_xml_table_disconnect(sqlite3_vtab *table) {
    sqlite_xml_table *xml_table = (sqlite_xml_table *)table;
    for (int index = 0; index < SQLITE_XML_ITEM_QUERIES; index++) {
        sxml_xquery_query_destroy(xml_table->item_queries[index]);
    }
    sqlite3_free(table);
    return SQLITE_OK;
}

/* The arguments are equality constraints on the hidden columns; idxNum
   has bit 0 for row_query, bit 1 for doc, bits 2.. for the paths, and
   the arguments come in that order. row_query and doc are required. */
static int sqlite_xml_table_best_index(sqlite3_vtab *table, sqlite3_index_info *info) {
    (void)table;
    int positions[2 + SQLITE_XML_TABLE_PATHS];
    for (int index = 0; index < 2 + SQLITE_XML_TABLE_PATHS; index++) {
        positions[index] = -1;
    }
    for (int index = 0; index < info->nConstraint; index++) {
        const struct sqlite3_index_constraint *constraint = &info->aConstraint[index];
        int argument = constraint->iColumn - SQLITE_XML_TABLE_ROW_QUERY;
        if (argument < 0 || constraint->op != SQLITE_INDEX_CONSTRAINT_EQ) {
            continue;
        }
        if (!constraint->usable) {
            return SQLITE_CONSTRAINT;
        }
        positions[argument] = index;
    }
    if (positions[0] < 0 || positions[1] < 0) {
        table->zErrMsg = sqlite3_mprintf("xmltable(row_query, doc [, path ...]) needs row_query and doc");
        return SQLITE_ERROR;
    }
    int next = 1;
    info->idxNum = 0;
    for (int argument = 0; argument < 2 + SQLITE_XML_TABLE_PATHS; argument++) {
        if (positions[argument] >= 0) {
            info->aConstraintUsage[positions[argument]].argvIndex = next++;
            info->aConstraintUsage[positions[argument]].omit = 1;
            info->idxNum |= 1 << argument;
        }
    }
    info->estimatedCost = 1000;
    info->estimatedRows = 100;
    return SQLITE_OK;
}

static int sqlite_xml_table_open(sqlite3_vtab *table, sqlite3_vtab_cursor **cursor) {
    (void)table;
    sqlite_xml_table_cursor *table_cursor = sqlite3_malloc(sizeof *table_cursor);
    if (table_cursor == NULL) {
        return SQLITE_NOMEM;
    }
    memset(table_cursor, 0, sizeof *table_cursor);
    *cursor = &table_cursor->base;
    return SQLITE_OK;
}

/* Lets go of the current result; with forgets, of the compiled queries
   too (the cursor closes). */
static void sqlite_xml_table_reset(sqlite_xml_table_cursor *cursor, int forgets) {
    sxml_sequence_release(cursor->items);
    cursor->items = sxml_sequence_empty();
    cursor->item_count = cursor->index = 0;
    if (!forgets) {
        return;
    }
    sxml_xquery_query_destroy(cursor->row_query);
    sqlite3_free(cursor->row_query_text);
    cursor->row_query = NULL;
    cursor->row_query_text = NULL;
    for (int index = 0; index < SQLITE_XML_TABLE_PATHS; index++) {
        sxml_xquery_query_destroy(cursor->paths[index]);
        sqlite3_free(cursor->path_texts[index]);
        cursor->paths[index] = NULL;
        cursor->path_texts[index] = NULL;
    }
}

static int sqlite_xml_table_close(sqlite3_vtab_cursor *cursor) {
    sqlite_xml_table_reset((sqlite_xml_table_cursor *)cursor, 1);
    sqlite3_free(cursor);
    return SQLITE_OK;
}

/* Compiles text as XQuery; the processor's error in zErrMsg when it fails. */
static sxml_xquery_query *sqlite_xml_table_compile(sqlite3_vtab *table, sqlite_xml_core *core, const char *text) {
    sxml_xquery_query *query = NULL;
    sxml_status status = sqlite_xml_compile_query(
        core, &(sqlite_xml_query_source){.text = {(const uint8_t *)text, strlen(text)}}, &query);
    if (status != SXML_STATUS_OK) {
        const sxml_error_code code = sqlite_xml_error_code(core, status);
        const sxml_byte_view description = core->error.diagnostic.description;
        sqlite3_free(table->zErrMsg);
        table->zErrMsg = sqlite3_mprintf("sxml: %.*s: %.*s (in %s)", (int)code.local_name.byte_count,
                                         code.local_name.bytes, (int)description.byte_count, description.bytes, text);
        return NULL;
    }
    return query;
}

static int sqlite_xml_table_filter(sqlite3_vtab_cursor *cursor, int index_number, const char *index_text,
                                   int argument_count, sqlite3_value **arguments) {
    (void)index_text, (void)argument_count;
    sqlite_xml_table_cursor *table_cursor = (sqlite_xml_table_cursor *)cursor;
    sqlite3_vtab *table = cursor->pVtab;
    sqlite_xml_connection *connection = ((sqlite_xml_table *)table)->connection;
    sqlite_xml_core *core = &connection->core;
    sqlite_xml_table_reset(table_cursor, 0);
    sqlite_xml_table *xml_table = (sqlite_xml_table *)table;
    int argument = 0;
    sqlite3_value *row_query = arguments[argument++];
    sqlite3_value *doc = arguments[argument++];
    for (int path = 0; path < SQLITE_XML_TABLE_PATHS; path++) {
        const char *text = (index_number & (1 << (path + 2))) ? (const char *)sqlite3_value_text(arguments[argument++])
                                                              : NULL;
        if (text != NULL && table_cursor->path_texts[path] != NULL && strcmp(text, table_cursor->path_texts[path]) == 0) {
            continue; /* the same path as the last row's */
        }
        sxml_xquery_query_destroy(table_cursor->paths[path]);
        sqlite3_free(table_cursor->path_texts[path]);
        table_cursor->paths[path] = NULL;
        table_cursor->path_texts[path] = NULL;
        if (text == NULL) {
            continue;
        }
        /* As XMLTABLE's columns: attributes, text, comments and processing
           instructions as their string values, elements and documents as
           XML, atomic items as themselves. */
        char *wrapped = sqlite3_mprintf(
            "for $sqlite_xml_item in (%s\n) return if ($sqlite_xml_item instance of attribute() or $sqlite_xml_item "
            "instance of text() or $sqlite_xml_item instance of comment() or $sqlite_xml_item instance of "
            "processing-instruction()) then string($sqlite_xml_item) else $sqlite_xml_item",
            text);
        if (wrapped == NULL) {
            return SQLITE_NOMEM;
        }
        table_cursor->paths[path] = sqlite_xml_table_compile(table, core, wrapped);
        sqlite3_free(wrapped);
        if (table_cursor->paths[path] == NULL) {
            return SQLITE_ERROR;
        }
        table_cursor->path_texts[path] = sqlite3_mprintf("%s", text);
    }
    for (int index = 0; index < SQLITE_XML_ITEM_QUERIES; index++) {
        if (xml_table->item_queries[index] == NULL &&
            (xml_table->item_queries[index] = sqlite_xml_table_compile(table, core, sqlite_xml_item_queries[index])) ==
                NULL) {
            return SQLITE_ERROR;
        }
    }
    if (sqlite3_value_type(row_query) == SQLITE_NULL || sqlite3_value_type(doc) == SQLITE_NULL) {
        return SQLITE_OK;
    }
    const char *row_text = (const char *)sqlite3_value_text(row_query);
    if (table_cursor->row_query_text == NULL || strcmp(row_text, table_cursor->row_query_text) != 0) {
        sxml_xquery_query_destroy(table_cursor->row_query);
        sqlite3_free(table_cursor->row_query_text);
        table_cursor->row_query_text = NULL;
        table_cursor->row_query = sqlite_xml_table_compile(table, core, row_text);
        if (table_cursor->row_query == NULL) {
            return SQLITE_ERROR;
        }
        table_cursor->row_query_text = sqlite3_mprintf("%s", row_text);
    }
    sxml_xquery_query *query = table_cursor->row_query;
    /* sqlite_xml_document reports through a context; a table has none, so
       it is opened here the same way, by hand. */
    sxml_sequence document = {0};
    sxml_status status = SXML_STATUS_OK;
    sxml_byte_view bytes = {sqlite3_value_blob(doc), (size_t)sqlite3_value_bytes(doc)};
    if (sqlite3_value_type(doc) == SQLITE_BLOB && xdmb_is_encoded(bytes)) {
        status = sqlite_xml_open_xdmb(core, (xdmb_open_request){.bytes = bytes, .schema = connection->schema},
                                      &document);
    } else if (sqlite3_value_type(doc) == SQLITE_BLOB && sqlite_xml_is_exi(bytes)) {
        status = sqlite_xml_parse_exi(core, &(sqlite_xml_exi_input){.bytes = bytes}, &document);
    } else {
        bytes = (sxml_byte_view){sqlite3_value_text(doc), (size_t)sqlite3_value_bytes(doc)};
        status = sqlite_xml_parse(core, bytes, &document);
    }
    if (status != SXML_STATUS_OK) {
        table->zErrMsg = sqlite3_mprintf("sxml: doc is not XML, XDMB or EXI");
        return SQLITE_ERROR;
    }
    status = sqlite_xml_evaluate_query(core, &(sqlite_xml_query_call){.query = query, .context = &document},
                                       &table_cursor->items);
    sxml_sequence_release(document);
    if (status == SXML_STATUS_OK) {
        status = sxml_sequence_count(table_cursor->items, NULL, &table_cursor->item_count);
    }
    if (status != SXML_STATUS_OK) {
        const sxml_error_code code = sqlite_xml_error_code(core, status);
        const sxml_byte_view description = core->error.diagnostic.description;
        table->zErrMsg = sqlite3_mprintf("sxml: %.*s: %.*s", (int)code.local_name.byte_count, code.local_name.bytes,
                                         (int)description.byte_count, description.bytes);
        return SQLITE_ERROR;
    }
    return SQLITE_OK;
}

static int sqlite_xml_table_next(sqlite3_vtab_cursor *cursor) {
    ((sqlite_xml_table_cursor *)cursor)->index++;
    return SQLITE_OK;
}

static int sqlite_xml_table_eof(sqlite3_vtab_cursor *cursor) {
    sqlite_xml_table_cursor *table_cursor = (sqlite_xml_table_cursor *)cursor;
    return table_cursor->index >= table_cursor->item_count;
}

static int sqlite_xml_table_rowid(sqlite3_vtab_cursor *cursor, sqlite3_int64 *rowid) {
    *rowid = (sqlite3_int64)((sqlite_xml_table_cursor *)cursor)->index + 1;
    return SQLITE_OK;
}

/* A column of the current row: query over the row's item, its result as
   xmlquery gives it. */
static int sqlite_xml_table_column(sqlite3_vtab_cursor *cursor, sqlite3_context *context, int column) {
    sqlite_xml_table_cursor *table_cursor = (sqlite_xml_table_cursor *)cursor;
    sqlite_xml_connection *connection = ((sqlite_xml_table *)cursor->pVtab)->connection;
    sqlite_xml_core *core = &connection->core;
    if (column == SQLITE_XML_TABLE_POSITION) {
        sqlite3_result_int64(context, (sqlite3_int64)table_cursor->index + 1);
        return SQLITE_OK;
    }
    sxml_item item = {0};
    if (sxml_sequence_get_item(table_cursor->items, (sxml_item_request){.item_index = table_cursor->index}, &item) !=
        SXML_STATUS_OK) {
        return SQLITE_ERROR;
    }
    sxml_item_retain(item);
    sxml_sequence value = sxml_sequence_from_item(item);
    if (column == SQLITE_XML_TABLE_XML) {
        sqlite_xml_result(context, connection, value);
        sxml_sequence_release(value);
        return SQLITE_OK;
    }
    sxml_xquery_query *query = NULL;
    switch (column) {
    case SQLITE_XML_TABLE_VALUE: query = ((sqlite_xml_table *)cursor->pVtab)->item_queries[SQLITE_XML_ITEM_VALUE]; break;
    case SQLITE_XML_TABLE_NAME: query = ((sqlite_xml_table *)cursor->pVtab)->item_queries[SQLITE_XML_ITEM_NAME]; break;
    case SQLITE_XML_TABLE_KIND: query = ((sqlite_xml_table *)cursor->pVtab)->item_queries[SQLITE_XML_ITEM_KIND]; break;
    case SQLITE_XML_TABLE_PATH: query = ((sqlite_xml_table *)cursor->pVtab)->item_queries[SQLITE_XML_ITEM_PATH]; break;
    default:
        if (column >= SQLITE_XML_TABLE_FIRST_PATH && column < SQLITE_XML_TABLE_FIRST_PATH + SQLITE_XML_TABLE_PATHS) {
            query = table_cursor->paths[column - SQLITE_XML_TABLE_FIRST_PATH];
        }
        break;
    }
    if (query == NULL) {
        sxml_sequence_release(value);
        return SQLITE_OK; /* NULL: a path column not asked for, or a hidden argument */
    }
    sxml_sequence result = {0};
    sxml_status status =
        sqlite_xml_evaluate_query(core, &(sqlite_xml_query_call){.query = query, .context = &value}, &result);
    if (status != SXML_STATUS_OK) {
        sqlite_xml_fail(context, core, status);
    } else {
        sqlite_xml_result(context, connection, result);
        sxml_sequence_release(result);
    }
    sxml_sequence_release(value);
    return SQLITE_OK;
}

static const sqlite3_module sqlite_xml_table_module = {
    .iVersion = 0,
    .xCreate = NULL, /* eponymous only: a table-valued function */
    .xConnect = sqlite_xml_table_connect,
    .xBestIndex = sqlite_xml_table_best_index,
    .xDisconnect = sqlite_xml_table_disconnect,
    .xOpen = sqlite_xml_table_open,
    .xClose = sqlite_xml_table_close,
    .xFilter = sqlite_xml_table_filter,
    .xNext = sqlite_xml_table_next,
    .xEof = sqlite_xml_table_eof,
    .xColumn = sqlite_xml_table_column,
    .xRowid = sqlite_xml_table_rowid,
};

/* What xmlquery, xmlexists and xmlquery_validated do with the result. */
typedef enum sqlite_xml_run_mode {
    /* xmlquery(query, doc [, files]): one atomic item as an SQL value,
       anything else serialized (SQL/XML XMLQUERY). */
    SQLITE_XML_RUN_QUERY,
    /* xmlexists(query, doc [, files]): 1 when the result is not empty,
       else 0 (SQL/XML XMLEXISTS: not the effective boolean value). */
    SQLITE_XML_RUN_EXISTS,
    /* xmlquery_validated(query, doc): over doc validated in memory with
       the connection's schema (xmlschema), the reference typed XDMB is
       compared with (fidelity_test.py). Spike only. */
    SQLITE_XML_RUN_VALIDATED,
} sqlite_xml_run_mode;

/* The query (argument 0, compiled once per statement as XQuery) over doc
   (argument 1). A third argument names an xmlfiles table whose rows
   fn:doc, fn:unparsed-text, module imports and schema imports read: the
   functions with it are registered as not deterministic, those without
   it read nothing and are deterministic. */
static void sqlite_xml_run(sqlite3_context *context, int argument_count, sqlite3_value **arguments,
                           sqlite_xml_run_mode mode) {
    if (sqlite3_value_type(arguments[0]) == SQLITE_NULL) {
        return;
    }
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    sqlite_xml_core *core = &connection->core;
    int reads_files = mode != SQLITE_XML_RUN_VALIDATED && argument_count > 2;
    if (reads_files && sqlite_xml_use_files(context, connection, arguments[2]) != SQLITE_OK) {
        return;
    }
    sxml_xquery_query *query = sqlite3_get_auxdata(context, 0);
    if (query == NULL) {
        const char *text = (const char *)sqlite3_value_text(arguments[0]);
        /* With files, relative references resolve against xmlfiles:/,
           so that a row's uri is the path below it (lib/tax.xqm imports
           rates.xqm as lib/rates.xqm). Module and schema imports are
           resolved here, at compile time. */
        static const char base[] = "xmlfiles:/";
        sxml_status status = sqlite_xml_compile_query(
            core,
            &(sqlite_xml_query_source){
                .text = {(const uint8_t *)text, strlen(text)},
                .static_base_uri = reads_files ? (sxml_byte_view){(const uint8_t *)base, sizeof base - 1}
                                               : (sxml_byte_view){0}},
            &query);
        if (status != SXML_STATUS_OK) {
            sqlite3_free(connection->files_table);
            connection->files_table = NULL;
            sqlite_xml_fail(context, core, status);
            return;
        }
        sqlite3_set_auxdata(context, 0, query, sqlite_xml_destroy_query);
        query = sqlite3_get_auxdata(context, 0);
        if (query == NULL) {
            sqlite3_free(connection->files_table);
            connection->files_table = NULL;
            sqlite3_result_error_nomem(context);
            return;
        }
    }
    sxml_sequence document = {0};
    int has_document = sqlite3_value_type(arguments[1]) != SQLITE_NULL;
    if (has_document) {
        if (!sqlite_xml_document(context, arguments[1], &document)) {
            sqlite3_free(connection->files_table);
            connection->files_table = NULL;
            return;
        }
        if (mode == SQLITE_XML_RUN_VALIDATED &&
            (connection->schema == NULL ||
             sqlite_xml_validate(core, connection->schema, &document) != SXML_STATUS_OK)) {
            sxml_sequence_release(document);
            sqlite3_result_error(context, "sxml: not valid (or no xmlschema)", -1);
            return;
        }
    }
    sxml_sequence result = {0};
    sxml_status status = sqlite_xml_evaluate_query(
        core, &(sqlite_xml_query_call){.query = query, .context = has_document ? &document : NULL}, &result);
    sqlite3_free(connection->files_table);
    connection->files_table = NULL;
    if (status != SXML_STATUS_OK) {
        sqlite_xml_fail(context, core, status);
    } else if (mode == SQLITE_XML_RUN_EXISTS) {
        uint64_t count = 0;
        if (sxml_sequence_count(result, NULL, &count) != SXML_STATUS_OK) {
            sqlite3_result_error(context, "sxml: cannot count the result", -1);
        } else {
            sqlite3_result_int(context, count > 0);
        }
    } else {
        sqlite_xml_result(context, connection, result);
    }
    sxml_sequence_release(result);
    sxml_sequence_release(document);
}

static void sqlite_xml_query(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    sqlite_xml_run(context, argument_count, arguments, SQLITE_XML_RUN_QUERY);
}

static void sqlite_xml_exists_query(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    sqlite_xml_run(context, argument_count, arguments, SQLITE_XML_RUN_EXISTS);
}

static void sqlite_xml_query_validated(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    sqlite_xml_run(context, argument_count, arguments, SQLITE_XML_RUN_VALIDATED);
}

/* ------------------------------------------------------------ Entry */

/* ---------------------------------------------- the -> and ->> operators */

/* The subtype SQLite's JSON functions give JSON text ('J', json.c), and
   ours for XML text. */
enum { SQLITE_XML_JSON_SUBTYPE = 74, SQLITE_XML_SUBTYPE = 88 };

/* Whether an operand is XML: text whose first character past white space
   (and a byte order mark) is '<', an XDMB blob, or a value of our XML
   subtype. JSON text never starts with '<'; JSONB is never "XDMB"... */
static int sqlite_xml_is_xml_operand(sqlite3_value *value) {
    if (sqlite3_value_subtype(value) == SQLITE_XML_SUBTYPE) {
        return 1;
    }
    if (sqlite3_value_type(value) == SQLITE_BLOB) {
        sxml_byte_view bytes = {sqlite3_value_blob(value), (size_t)sqlite3_value_bytes(value)};
        return xdmb_is_encoded(bytes);
    }
    if (sqlite3_value_type(value) != SQLITE_TEXT) {
        return 0;
    }
    const unsigned char *text = sqlite3_value_text(value);
    int length = sqlite3_value_bytes(value);
    int at = 0;
    if (length >= 3 && text[0] == 0xEF && text[1] == 0xBB && text[2] == 0xBF) {
        at = 3;
    }
    while (at < length && (text[at] == ' ' || text[at] == '\t' || text[at] == '\n' || text[at] == '\r')) {
        at++;
    }
    return at < length && text[at] == '<';
}

/* SQLite's own operator on a JSON operand, answered by the private
   connection: its value exactly, and the JSON subtype where SQLite gives
   one (-> only). Subtypes do not cross connections, so that rule is ours;
   jsonarrow_test.py checks it. */
static void sqlite_xml_json_operator(sqlite3_context *context, sqlite3_value **arguments, int is_double) {
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    if (connection->json == NULL) {
        if (sqlite3_open_v2(":memory:", &connection->json, SQLITE_OPEN_READWRITE | SQLITE_OPEN_MEMORY, NULL) !=
                SQLITE_OK ||
            sqlite3_prepare_v2(connection->json, "select ?1 -> ?2", -1, &connection->json_arrow, NULL) != SQLITE_OK ||
            sqlite3_prepare_v2(connection->json, "select ?1 ->> ?2", -1, &connection->json_double_arrow,
                               NULL) != SQLITE_OK) {
            sqlite3_result_error(context, "sxml: cannot open the JSON connection", -1);
            return;
        }
    }
    sqlite3_stmt *statement = is_double ? connection->json_double_arrow : connection->json_arrow;
    sqlite3_bind_value(statement, 1, arguments[0]);
    sqlite3_bind_value(statement, 2, arguments[1]);
    int step = sqlite3_step(statement);
    if (step == SQLITE_ROW) {
        sqlite3_result_value(context, sqlite3_column_value(statement, 0));
        /* ->: JSON text, of the JSON subtype; ->>: an SQL value, of none,
           objects and arrays included (jsonarrow_test.py) */
        if (!is_double && sqlite3_column_type(statement, 0) != SQLITE_NULL) {
            sqlite3_result_subtype(context, SQLITE_XML_JSON_SUBTYPE);
        }
    } else {
        sqlite3_result_error(context, sqlite3_errmsg(connection->json), -1);
    }
    sqlite3_reset(statement);
    sqlite3_clear_bindings(statement);
}

/* doc -> expr: the XPath result as XML (nodes serialized, of our XML
   subtype; an atomic value as text); doc ->> expr: an SQL value, as
   xml_xpath gives, nodes atomized. Any other left operand: SQLite's. */
static void sqlite_xml_arrow(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    (void)argument_count;
    if (!sqlite_xml_is_xml_operand(arguments[0])) {
        sqlite_xml_json_operator(context, arguments, 0);
        return;
    }
    sqlite_xml_evaluate(context, arguments, SQLITE_XML_MODE_XPATH);
    if (sqlite3_value_type(arguments[1]) != SQLITE_NULL) {
        sqlite3_result_subtype(context, SQLITE_XML_SUBTYPE);
    }
}

static void sqlite_xml_double_arrow(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    (void)argument_count;
    if (!sqlite_xml_is_xml_operand(arguments[0])) {
        sqlite_xml_json_operator(context, arguments, 1);
        return;
    }
    sqlite_xml_evaluate(context, arguments, SQLITE_XML_MODE_ATOMIZE);
}

/* ------------------------------------------------ xmlagg, xmlconcat */

/*
 * xmlagg(x) (SQL/XML XMLAGG) and xmlconcat(x, ...) (XMLCONCAT): the XML
 * values of a group, or of the arguments, in order, as one XDMB document
 * whose children are theirs: document { $x1, $x2, ... }. A value is XDMB,
 * EXI or text; text that is not a document is XML content (a fragment,
 * as xmlquery returns for several nodes, or plain text, which becomes a
 * text node). NULLs are skipped; none left gives NULL. xmlagg is also a
 * window function: SQLite calls xInverse for the oldest row of the frame,
 * so the parts are a queue.
 */

typedef struct sqlite_xml_part {
    /* A document node, or a fragment's nodes. */
    sxml_sequence value;
    /* The copy of an XDMB blob value reads (SQLite's bytes last for one
       call only), or NULL. */
    void *bytes;
} sqlite_xml_part;

typedef struct sqlite_xml_aggregate {
    sqlite_xml_part *parts;
    size_t first;
    size_t count;
    size_t capacity;
} sqlite_xml_aggregate;

static void sqlite_xml_part_release(sqlite_xml_part *part) {
    sxml_sequence_release(part->value);
    sqlite3_free(part->bytes);
    *part = (sqlite_xml_part){0};
}

/* One of the connection's own queries, compiled at its first use. */
static sxml_xquery_query *sqlite_xml_own_query(sqlite3_context *context, sxml_xquery_query **slot, const char *text) {
    if (*slot == NULL) {
        sqlite_xml_connection *connection = sqlite3_user_data(context);
        sxml_status status = sqlite_xml_compile_query(
            &connection->core, &(sqlite_xml_query_source){.text = {(const uint8_t *)text, strlen(text)}}, slot);
        if (status != SXML_STATUS_OK) {
            *slot = NULL;
            sqlite_xml_fail(context, &connection->core, status);
        }
    }
    return *slot;
}

/* argument as a part; 0 with the error set. */
static int sqlite_xml_part_make(sqlite3_context *context, sqlite3_value *argument, sqlite_xml_part *part) {
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    sqlite_xml_core *core = &connection->core;
    *part = (sqlite_xml_part){0};
    int made = 0;
    sxml_byte_view bytes = {sqlite3_value_blob(argument), (size_t)sqlite3_value_bytes(argument)};
    if (sqlite3_value_type(argument) == SQLITE_BLOB && xdmb_is_encoded(bytes)) {
        part->bytes = sqlite3_malloc64(bytes.byte_count);
        if (part->bytes == NULL) {
            sqlite3_result_error_nomem(context);
            return 0;
        }
        memcpy(part->bytes, bytes.bytes, bytes.byte_count);
        made = sqlite_xml_open_blob(context, (sxml_byte_view){part->bytes, bytes.byte_count}, &part->value);
    } else if (sqlite3_value_type(argument) == SQLITE_BLOB && sqlite_xml_is_exi(bytes)) {
        made = sqlite_xml_document(context, argument, &part->value); /* decoded into a tree of its own */
    } else {
        bytes.bytes = sqlite3_value_text(argument);
        bytes.byte_count = (size_t)sqlite3_value_bytes(argument);
        /* Content, parsed inside an element whose nodes are then taken
           out: a fragment, plain text, or a document without a prolog all
           read the same as content. A document with an XML declaration or
           a DOCTYPE, or content that does not parse, is parsed as a
           document. */
        size_t skip = 0;
        while (skip < bytes.byte_count && (bytes.bytes[skip] == ' ' || bytes.bytes[skip] == '\t' ||
                                           bytes.bytes[skip] == '\n' || bytes.bytes[skip] == '\r')) {
            skip++;
        }
        int has_prolog = (bytes.byte_count - skip >= 5 && memcmp(bytes.bytes + skip, "<?xml", 5) == 0) ||
                         (bytes.byte_count - skip >= 9 && memcmp(bytes.bytes + skip, "<!DOCTYPE", 9) == 0) ||
                         (bytes.byte_count >= 3 && memcmp(bytes.bytes, "\xEF\xBB\xBF", 3) == 0);
        sxml_sequence element = {0};
        sxml_status status = SXML_STATUS_INVALID_ARGUMENT; /* of the element: none yet */
        sxml_xquery_query *nodes = NULL;
        if (!has_prolog) {
            static const char open[] = "<sqlite-xml-content>", close[] = "</sqlite-xml-content>";
            nodes = sqlite_xml_own_query(context, &connection->fragment_nodes, "/*/node()");
            if (nodes == NULL) {
                return 0;
            }
            char *wrapped = sqlite3_mprintf("%s%.*s%s", open, (int)bytes.byte_count, bytes.bytes, close);
            if (wrapped == NULL) {
                sqlite3_result_error_nomem(context);
                return 0;
            }
            status = sqlite_xml_parse(core, (sxml_byte_view){(const uint8_t *)wrapped, strlen(wrapped)}, &element);
            sqlite3_free(wrapped);
        }
        if (status == SXML_STATUS_OK) {
            status = sqlite_xml_evaluate_query(core, &(sqlite_xml_query_call){.query = nodes, .context = &element},
                                               &part->value);
            sxml_sequence_release(element); /* the nodes keep their tree */
        } else {
            status = sqlite_xml_parse(core, bytes, &part->value);
        }
        made = status == SXML_STATUS_OK;
        if (!made) {
            sqlite_xml_fail(context, core, status);
        }
    }
    if (!made) {
        sqlite_xml_part_release(part);
        return 0;
    }
    return 1;
}

/* The result: document { parts } as XDMB; NULL for no parts. */
static void sqlite_xml_combine(sqlite3_context *context, const sqlite_xml_part *parts, size_t count) {
    if (count == 0) {
        sqlite3_result_null(context);
        return;
    }
    sqlite_xml_connection *connection = sqlite3_user_data(context);
    sqlite_xml_core *core = &connection->core;
    sxml_xquery_query *combine = sqlite_xml_own_query(context, &connection->combine, "document { . }");
    if (combine == NULL) {
        return;
    }
    sxml_sequence *sequences = sqlite3_malloc64(count * sizeof *sequences);
    if (sequences == NULL) {
        sqlite3_result_error_nomem(context);
        return;
    }
    for (size_t index = 0; index < count; index++) {
        sequences[index] = parts[index].value;
    }
    sxml_sequence all = {0};
    sxml_status status = sxml_sequence_concatenate(core->heap, (sxml_sequence_view){sequences, count}, &all);
    sqlite3_free(sequences);
    if (status != SXML_STATUS_OK) {
        sqlite3_result_error_nomem(context);
        return;
    }
    sxml_sequence document = {0};
    status = sqlite_xml_evaluate_query(core, &(sqlite_xml_query_call){.query = combine, .context = &all}, &document);
    sxml_sequence_release(all);
    if (status != SXML_STATUS_OK) {
        sqlite_xml_fail(context, core, status);
        return;
    }
    sxml_item item = {0};
    sxml_node_reference node = {0};
    xdmb_bytes encoded = {0};
    status = sxml_sequence_get_item(document, (sxml_item_request){0}, &item);
    if (status == SXML_STATUS_OK) {
        status = sxml_item_get_node(item, &node);
    }
    if (status == SXML_STATUS_OK) {
        status = xdmb_encode(
            &(xdmb_encode_request){.tree = node.tree,
                                   .type_registry = sxml_processor_get_type_registry(core->processor)},
            &encoded);
    }
    if (status == SXML_STATUS_OK) {
        sqlite3_result_blob64(context, encoded.bytes, encoded.byte_count, SQLITE_TRANSIENT);
        xdmb_free(&encoded);
    } else {
        sqlite3_result_error(context, "sxml: cannot encode", -1);
    }
    sxml_sequence_release(document);
}

static void sqlite_xml_agg_step(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    (void)argument_count;
    if (sqlite3_value_type(arguments[0]) == SQLITE_NULL) {
        return;
    }
    sqlite_xml_aggregate *aggregate = sqlite3_aggregate_context(context, sizeof *aggregate);
    if (aggregate == NULL) {
        sqlite3_result_error_nomem(context);
        return;
    }
    if (aggregate->first + aggregate->count == aggregate->capacity) {
        if (aggregate->first > 0) { /* a sliding frame: move the queue down */
            memmove(aggregate->parts, aggregate->parts + aggregate->first, aggregate->count * sizeof *aggregate->parts);
            aggregate->first = 0;
        } else {
            size_t capacity = aggregate->capacity ? 2 * aggregate->capacity : 16;
            sqlite_xml_part *parts = sqlite3_realloc64(aggregate->parts, capacity * sizeof *parts);
            if (parts == NULL) {
                sqlite3_result_error_nomem(context);
                return;
            }
            aggregate->parts = parts;
            aggregate->capacity = capacity;
        }
    }
    if (sqlite_xml_part_make(context, arguments[0], &aggregate->parts[aggregate->first + aggregate->count])) {
        aggregate->count++;
    }
}

static void sqlite_xml_agg_inverse(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    (void)argument_count;
    if (sqlite3_value_type(arguments[0]) == SQLITE_NULL) {
        return; /* skipped by the step too */
    }
    sqlite_xml_aggregate *aggregate = sqlite3_aggregate_context(context, sizeof *aggregate);
    if (aggregate != NULL && aggregate->count > 0) {
        sqlite_xml_part_release(&aggregate->parts[aggregate->first]);
        aggregate->first++;
        aggregate->count--;
    }
}

static void sqlite_xml_agg_value(sqlite3_context *context) {
    sqlite_xml_aggregate *aggregate = sqlite3_aggregate_context(context, 0);
    if (aggregate == NULL) {
        sqlite3_result_null(context);
        return;
    }
    sqlite_xml_combine(context, aggregate->parts + aggregate->first, aggregate->count);
}

static void sqlite_xml_agg_final(sqlite3_context *context) {
    sqlite_xml_agg_value(context);
    sqlite_xml_aggregate *aggregate = sqlite3_aggregate_context(context, 0);
    if (aggregate != NULL) {
        for (size_t index = 0; index < aggregate->count; index++) {
            sqlite_xml_part_release(&aggregate->parts[aggregate->first + index]);
        }
        sqlite3_free(aggregate->parts);
    }
}

static void sqlite_xml_concat(sqlite3_context *context, int argument_count, sqlite3_value **arguments) {
    sqlite_xml_part *parts = sqlite3_malloc64((size_t)(argument_count ? argument_count : 1) * sizeof *parts);
    if (parts == NULL) {
        sqlite3_result_error_nomem(context);
        return;
    }
    size_t count = 0;
    int failed = 0;
    for (int index = 0; index < argument_count && !failed; index++) {
        if (sqlite3_value_type(arguments[index]) != SQLITE_NULL) {
            failed = !sqlite_xml_part_make(context, arguments[index], &parts[count]);
            count += !failed;
        }
    }
    if (!failed) {
        sqlite_xml_combine(context, parts, count);
    }
    for (size_t index = 0; index < count; index++) {
        sqlite_xml_part_release(&parts[index]);
    }
    sqlite3_free(parts);
}

static void sqlite_xml_connection_destroy(void *state) {
    sqlite_xml_connection *connection = state;
    sqlite3_finalize(connection->json_arrow);
    sqlite3_finalize(connection->json_double_arrow);
    sqlite3_close(connection->json);
    sxml_schema_destroy(connection->exi_schema);
    sxml_schema_destroy(connection->schema);
    sxml_xquery_query_destroy(connection->combine);
    sxml_xquery_query_destroy(connection->fragment_nodes);
    sqlite_xml_core_destroy(&connection->helper);
    sqlite_xml_core_destroy(&connection->core);
    sqlite3_free(connection->files_table);
    sqlite3_free(connection);
}

static int sqlite_xml_register(sqlite3 *database, char **error_message, int with_operators) {
    sqlite_xml_connection *connection = sqlite3_malloc(sizeof *connection);
    if (connection == NULL) {
        return SQLITE_NOMEM;
    }
    memset(connection, 0, sizeof *connection);
    connection->database = database;
    if (sqlite_xml_core_create(&connection->core,
                               (sxml_resource_resolver){.state = connection, .operations = &sqlite_xml_resolver},
                               SXML_SOURCE_LOCATION_POLICY_ALWAYS) != SXML_STATUS_OK) {
        sqlite3_free(connection);
        *error_message = sqlite3_mprintf("sxml: cannot create a processor");
        return SQLITE_ERROR;
    }
    /* Names and argument order of SQL/XML (ISO/IEC 9075-14) where it has
       the function; the rest in its style. Deterministic and innocuous
       unless marked: those reading an xmlfiles table (a third argument)
       are neither, so they can be in no index, and are direct-only. */
    enum { READS_FILES = 1 };
    static const struct {
        const char *name;
        int argument_count;
        void (*function)(sqlite3_context *, int, sqlite3_value **);
        int flags;
        int reads;
    } all_functions[] = {
        /* the operators first, so that the last registration (owning the
           state) is the same either way */
        {"->", 2, sqlite_xml_arrow, SQLITE_SUBTYPE | SQLITE_RESULT_SUBTYPE, 0},
        {"->>", 2, sqlite_xml_double_arrow, SQLITE_SUBTYPE | SQLITE_RESULT_SUBTYPE, 0},
        {"xmlparse", 1, sqlite_xml_xmlb, 0, 0},
        {"xmlparse", 2, sqlite_xml_xmlb, 0, 0},
        {"xmlserialize", 1, sqlite_xml_xml, 0, 0},
        {"xmlquery", 2, sqlite_xml_query, SQLITE_RESULT_SUBTYPE, 0},
        {"xmlquery", 3, sqlite_xml_query, SQLITE_RESULT_SUBTYPE, READS_FILES},
        {"xmlexists", 2, sqlite_xml_exists_query, 0, 0},
        {"xmlexists", 3, sqlite_xml_exists_query, 0, READS_FILES},
        {"xmlexi", -1, sqlite_xml_exi, 0, 0},
        {"xmlconcat", -1, sqlite_xml_concat, 0, 0},
        /* spike only */
        {"xmlschema", 1, sqlite_xml_schema, 0, 0},
        {"xmlparse_approximate", 0, sqlite_xml_approximate, 0, 0},
        {"xmlquery_validated", 2, sqlite_xml_query_validated, 0, 0},
        {"xmlexi_schema", 2, sqlite_xml_exi_schema, 0, 0},
    };
    const size_t first = with_operators ? 0 : 2;
    const size_t count = sizeof all_functions / sizeof all_functions[0];
    int result = SQLITE_OK;
    for (size_t index = first; index < count && result == SQLITE_OK; index++) {
        /* The last registration owns the connection state. */
        int is_last = index + 1 == count;
        int flags = all_functions[index].reads ? SQLITE_DIRECTONLY
                                               : SQLITE_DETERMINISTIC | SQLITE_INNOCUOUS;
        result = sqlite3_create_function_v2(database, all_functions[index].name, all_functions[index].argument_count,
                                            SQLITE_UTF8 | flags | all_functions[index].flags, connection,
                                            all_functions[index].function, NULL, NULL,
                                            is_last ? sqlite_xml_connection_destroy : NULL);
    }
    if (result == SQLITE_OK) {
        /* an aggregate, and a window function (xValue, xInverse) */
        result = sqlite3_create_window_function(database, "xmlagg", 1,
                                                SQLITE_UTF8 | SQLITE_DETERMINISTIC | SQLITE_INNOCUOUS, connection,
                                                sqlite_xml_agg_step, sqlite_xml_agg_final, sqlite_xml_agg_value,
                                                sqlite_xml_agg_inverse, NULL);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_create_module(database, "xmlfiles", &sqlite_xml_files_module, NULL);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_create_module(database, "xmltable", &sqlite_xml_table_module, connection);
    }
    return result;
}


#ifdef _WIN32
__declspec(dllexport)
#endif
int sqlite3_xml_init(sqlite3 *database, char **error_message, const sqlite3_api_routines *api) {
    SQLITE_EXTENSION_INIT2(api);
    return sqlite_xml_register(database, error_message, 0);
}

/* The named functions and the operators -> and ->>, opt-in because they
   replace SQLite's own on this connection (which still answer for every
   operand that is not XML): .load ./xml sqlite3_xml_operators_init */
#ifdef _WIN32
__declspec(dllexport)
#endif
int sqlite3_xml_operators_init(sqlite3 *database, char **error_message, const sqlite3_api_routines *api) {
    SQLITE_EXTENSION_INIT2(api);
    return sqlite_xml_register(database, error_message, 1);
}
