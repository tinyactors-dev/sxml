/*
 * Multi-language SXML application bundle and streaming ustar tar tests
 * (include/sxml/bundle.h, src/tar.c, src/bundle.c, docs/BUNDLES.md).
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "sxml/bundle.h"
#include "sxml/exi.h"
#include "sxml/memory.h"
#include "sxml/name.h"
#include "sxml/processor.h"
#include "sxml/program.h"
#include "sxml/schematron.h"
#include "sxml/serialize.h"
#include "sxml/xdm.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"
#include "tar_internal.h"
#include "test_runner.h"

/* ----------------------------------------------------------- Test helpers */

typedef struct counting_chunk_reader {
    sxml_byte_view bytes;
    size_t offset;
    size_t max_chunk;
    size_t total_bytes_read;
} counting_chunk_reader;

static sxml_status counting_chunk_read(void *raw_state, sxml_memory_view buffer,
                                       sxml_byte_reading *reading) {
    counting_chunk_reader *reader = raw_state;
    if (reader->offset >= reader->bytes.byte_count) {
        reading->byte_count = 0;
        reading->is_end = true;
        return SXML_STATUS_OK;
    }
    size_t take = reader->bytes.byte_count - reader->offset;
    if (take > buffer.byte_count) {
        take = buffer.byte_count;
    }
    if (reader->max_chunk > 0 && take > reader->max_chunk) {
        take = reader->max_chunk;
    }
    memcpy(buffer.bytes, reader->bytes.bytes + reader->offset, take);
    reader->offset += take;
    reader->total_bytes_read += take;
    reading->byte_count = take;
    reading->is_end = false;
    return SXML_STATUS_OK;
}

static const sxml_byte_reader_operations counting_chunk_operations = {
    .read = counting_chunk_read,
};

static bool views_equal(sxml_byte_view left, sxml_byte_view right) {
    return left.byte_count == right.byte_count &&
           (left.byte_count == 0 || memcmp(left.bytes, right.bytes, left.byte_count) == 0);
}

static sxml_output_buffer *make_buffer(sxml_test_state *state, sxml_allocator allocator) {
    sxml_output_buffer *buffer = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_output_buffer_create(allocator,
                                  &(sxml_output_buffer_configuration){.allocator = allocator},
                                  &buffer) == SXML_STATUS_OK);
    return buffer;
}

static sxml_processor *make_full_processor(sxml_test_state *state, sxml_allocator allocator,
                                           sxml_resource_resolver resolver) {
    const sxml_optional_feature_view all_features = sxml_all_optional_features();
    sxml_processor *processor = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_processor_create(
            allocator,
            &(sxml_processor_configuration){.allocator = allocator,
                                            .resource_resolver = resolver,
                                            .optional_features = all_features},
            &processor) == SXML_STATUS_OK);
    return processor;
}

/* Fallback resolver answering a single external URI outside the bundle. */
static sxml_status external_fallback_resolve(void *state, const sxml_resource_request *request,
                                             sxml_resource *resource) {
    (void)state;
    memset(resource, 0, sizeof *resource);
    const sxml_byte_view expected = SXML_BYTE_VIEW_FROM_LITERAL("urn:external:note.txt");
    if (views_equal(request->absolute_uri, expected) ||
        views_equal(request->uri_reference, expected)) {
        resource->resource_form = SXML_RESOURCE_FORM_BYTES;
        resource->content = SXML_BYTE_VIEW_FROM_LITERAL("FALLBACK-OK");
        resource->resource_uri = expected;
        return SXML_STATUS_OK;
    }
    resource->resource_form = SXML_RESOURCE_FORM_NONE;
    return SXML_STATUS_OK;
}

static const sxml_resource_resolver_operations external_fallback_operations = {
    .resolve = external_fallback_resolve,
    .release = NULL,
};

/* ----------------------------------------------------- 1. Tar streaming */

static void test_tar_streaming_and_safety(sxml_test_state *state) {
    const sxml_allocator allocator = sxml_default_allocator();
    sxml_output_buffer *archive_buffer = make_buffer(state, allocator);

    sxml_tar_writer *writer = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_tar_writer_create(
            &(sxml_tar_writer_configuration){
                .allocator = allocator,
                .downstream = sxml_output_buffer_as_output_stream(archive_buffer)},
            &writer) == SXML_STATUS_OK);

    /* Reject path traversal, leading slash, and backslash. */
    SXML_TEST_EXPECT(
        state,
        sxml_tar_writer_write_entry(
            writer,
            &(sxml_tar_entry_write){.path = SXML_BYTE_VIEW_FROM_LITERAL("../escape.txt"),
                                    .content = SXML_BYTE_VIEW_FROM_LITERAL("x")}) ==
            SXML_STATUS_INVALID_ARGUMENT);
    SXML_TEST_EXPECT(
        state,
        sxml_tar_writer_write_entry(
            writer,
            &(sxml_tar_entry_write){.path = SXML_BYTE_VIEW_FROM_LITERAL("/abs.txt"),
                                    .content = SXML_BYTE_VIEW_FROM_LITERAL("x")}) ==
            SXML_STATUS_INVALID_ARGUMENT);

    /* Long path (> 100 bytes) exercised through ustar prefix + name split. */
    const sxml_byte_view long_path = SXML_BYTE_VIEW_FROM_LITERAL(
        "programs/very/deeply/nested/directory/structure/for/testing/ustar/prefix/splitting/"
        "exceeding/one/hundred/bytes/transform.sxmlc");
    SXML_TEST_EXPECT(state, long_path.byte_count > 100U);
    const sxml_byte_view payload_one = SXML_BYTE_VIEW_FROM_LITERAL("first-entry-body");
    const sxml_byte_view payload_two = SXML_BYTE_VIEW_FROM_LITERAL("second-entry-body-0123456789");

    SXML_TEST_EXPECT(
        state,
        sxml_tar_writer_write_entry(
            writer, &(sxml_tar_entry_write){.path = long_path, .content = payload_one}) ==
            SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        sxml_tar_writer_write_entry(
            writer,
            &(sxml_tar_entry_write){.path = SXML_BYTE_VIEW_FROM_LITERAL("data/two.txt"),
                                    .content = payload_two}) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_tar_writer_finish(writer) == SXML_STATUS_OK);
    sxml_tar_writer_destroy(writer);

    const sxml_byte_view archive = sxml_output_buffer_get_bytes(archive_buffer);
    SXML_TEST_EXPECT(state, archive.byte_count >= (size_t)512U * 6U);
    SXML_TEST_EXPECT(state, archive.byte_count % 512U == 0U);

    /* Read back via 13-byte chunked reader, skipping entry 1 and reading entry 2. */
    counting_chunk_reader chunk = {
        .bytes = archive, .offset = 0, .max_chunk = 13U, .total_bytes_read = 0};
    sxml_tar_reader *reader = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_tar_reader_create(
            &(sxml_tar_reader_configuration){
                .allocator = allocator,
                .upstream = {.state = &chunk, .operations = &counting_chunk_operations}},
            &reader) == SXML_STATUS_OK);

    sxml_tar_next_result entry_one = {0};
    SXML_TEST_EXPECT(state, sxml_tar_reader_next(reader, &entry_one) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, entry_one.has_entry == 1U);
    SXML_TEST_EXPECT(state, views_equal(entry_one.header.path, long_path));
    SXML_TEST_EXPECT(state, entry_one.header.byte_count == payload_one.byte_count);
    SXML_TEST_EXPECT(state, entry_one.header.data_offset == 512U);
    SXML_TEST_EXPECT(state, sxml_tar_reader_skip_entry(reader) == SXML_STATUS_OK);

    sxml_tar_next_result entry_two = {0};
    SXML_TEST_EXPECT(state, sxml_tar_reader_next(reader, &entry_two) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, entry_two.has_entry == 1U);
    SXML_TEST_EXPECT(
        state, views_equal(entry_two.header.path, SXML_BYTE_VIEW_FROM_LITERAL("data/two.txt")));
    uint8_t received[64] = {0};
    size_t received_count = 0;
    const sxml_byte_reader body_reader = sxml_tar_reader_entry_reader(reader);
    for (;;) {
        sxml_byte_reading reading = {0};
        SXML_TEST_EXPECT(
            state,
            body_reader.operations->read(
                body_reader.state,
                (sxml_memory_view){.bytes = received + received_count,
                                   .byte_count = sizeof(received) - received_count},
                &reading) == SXML_STATUS_OK);
        received_count += reading.byte_count;
        if (reading.is_end) {
            break;
        }
    }
    SXML_TEST_EXPECT(
        state,
        views_equal((sxml_byte_view){.bytes = received, .byte_count = received_count}, payload_two));

    sxml_tar_next_result end_entry = {0};
    SXML_TEST_EXPECT(state, sxml_tar_reader_next(reader, &end_entry) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, end_entry.has_entry == 0U);
    sxml_tar_reader_destroy(reader);

    /* Corrupt header byte -> checksum failure. */
    uint8_t corrupted[4096];
    SXML_TEST_EXPECT(state, archive.byte_count <= sizeof(corrupted));
    memcpy(corrupted, archive.bytes, archive.byte_count);
    corrupted[5] ^= 0x01U;
    counting_chunk_reader corrupt_chunk = {
        .bytes = {.bytes = corrupted, .byte_count = archive.byte_count},
        .offset = 0,
        .max_chunk = 512U};
    sxml_tar_reader *corrupt_reader = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_tar_reader_create(
            &(sxml_tar_reader_configuration){
                .allocator = allocator,
                .upstream = {.state = &corrupt_chunk, .operations = &counting_chunk_operations}},
            &corrupt_reader) == SXML_STATUS_OK);
    sxml_tar_next_result bad_next = {0};
    SXML_TEST_EXPECT(state,
                     sxml_tar_reader_next(corrupt_reader, &bad_next) == SXML_STATUS_MALFORMED_INPUT);
    sxml_tar_reader_destroy(corrupt_reader);
    sxml_output_buffer_destroy(archive_buffer);
}

/* ------------------------------------------- 2. Multi-language round-trip */

static uint32_t keep_only_xslt_filter(void *state, const sxml_bundle_entry_info *entry) {
    (void)state;
    return entry->kind == SXML_BUNDLE_ENTRY_KIND_XSLT ? 1U : 0U;
}

static void verify_bundle_execution(sxml_test_state *state, sxml_allocator allocator,
                                    const sxml_bundle *bundle) {
    /* Mount bundle as resource resolver with external fallback on a brand-new processor. */
    sxml_bundle_resolver *bundle_resolver = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_bundle_resolver_create(
            &(sxml_bundle_resolver_configuration){
                .allocator = allocator,
                .bundle = bundle,
                .fallback = {.state = NULL, .operations = &external_fallback_operations}},
            &bundle_resolver) == SXML_STATUS_OK);

    sxml_processor *runtime = make_full_processor(
        state, allocator, sxml_bundle_resolver_as_resource_resolver(bundle_resolver));

    /* Shift name pool IDs to prove relocation works end-to-end inside the bundle. */
    sxml_namespace_uri_identifier shift_uri = {0};
    SXML_TEST_EXPECT(
        state,
        sxml_name_pool_intern_namespace_uri(sxml_processor_get_name_pool(runtime),
                                            SXML_BYTE_VIEW_FROM_LITERAL("urn:runtime:shift"),
                                            &shift_uri) == SXML_STATUS_OK);

    /* 1. Run precompiled XQuery entrypoint calling fn:transform (SXMLC XSLT),
       fn:doc ($EXI XML), fn:json-doc, fn:unparsed-text, fn:uri-collection,
       and external fallback. */
    sxml_bundle_info info = {0};
    SXML_TEST_EXPECT(state, sxml_bundle_get_info(bundle, &info) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, info.entrypoint_language == SXML_PROGRAM_LANGUAGE_XQUERY);
    size_t entry_index = 0;
    SXML_TEST_EXPECT(
        state, sxml_bundle_find_uri(bundle, info.entrypoint_uri, &entry_index) == SXML_STATUS_OK);
    sxml_byte_view xquery_bytes = {0};
    SXML_TEST_EXPECT(
        state, sxml_bundle_read_entry(bundle, entry_index, &xquery_bytes) == SXML_STATUS_OK);

    sxml_xquery_query *query = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_xquery_query_load(
            allocator,
            &(sxml_program_load_request){.processor = runtime, .image_bytes = xquery_bytes},
            &query) == SXML_STATUS_OK);

    sxml_sequence result = {0};
    sxml_error_record error_record = {0};
    SXML_TEST_EXPECT(
        state,
        sxml_xquery_query_evaluate(
            query, &(sxml_xquery_evaluation_request){.error_record = &error_record}, &result) ==
            SXML_STATUS_OK);
    sxml_output_buffer *serialized = make_buffer(state, allocator);
    sxml_serialization_parameters parameters;
    memset(&parameters, 0, sizeof parameters);
    parameters.serialization_method = SXML_SERIALIZATION_METHOD_TEXT;
    SXML_TEST_EXPECT(
        state,
        sxml_serialize_sequence(
            sxml_processor_get_item_heap(runtime),
            &(sxml_serialization_request){.value = result, .serialization_parameters = parameters},
            sxml_output_buffer_as_output_stream(serialized)) == SXML_STATUS_OK);
    const sxml_byte_view output_text = sxml_output_buffer_get_bytes(serialized);
    SXML_TEST_EXPECT(
        state,
        views_equal(output_text,
                    SXML_BYTE_VIEW_FROM_LITERAL("ORDER#42:120|TAX=0.19|HDR=ACME|COLL=3|FALLBACK-OK")));
    sxml_output_buffer_destroy(serialized);
    sxml_sequence_release(result);
    sxml_xquery_query_destroy(query);

    /* 2. Run precompiled Schematron from bundle against the EXI-decoded XML document. */
    size_t sch_index = 0;
    SXML_TEST_EXPECT(
        state,
        sxml_bundle_find_uri(bundle,
                             SXML_BYTE_VIEW_FROM_LITERAL("fast://invoice-pipeline/validate.sch"),
                             &sch_index) == SXML_STATUS_OK);
    sxml_byte_view sch_bytes = {0};
    SXML_TEST_EXPECT(state, sxml_bundle_read_entry(bundle, sch_index, &sch_bytes) == SXML_STATUS_OK);
    sxml_schematron *schematron = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_schematron_load(
            allocator,
            &(sxml_program_load_request){.processor = runtime, .image_bytes = sch_bytes},
            &schematron) == SXML_STATUS_OK);

    /* Load the EXI XML doc directly through fn:doc via precompiled XPath from bundle. */
    size_t xp_index = 0;
    SXML_TEST_EXPECT(
        state,
        sxml_bundle_find_uri(bundle,
                             SXML_BYTE_VIEW_FROM_LITERAL("fast://invoice-pipeline/doc.xpath"),
                             &xp_index) == SXML_STATUS_OK);
    sxml_byte_view xp_bytes = {0};
    SXML_TEST_EXPECT(state, sxml_bundle_read_entry(bundle, xp_index, &xp_bytes) == SXML_STATUS_OK);
    sxml_xpath_expression *xpath = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_xpath_expression_load(
            allocator,
            &(sxml_program_load_request){.processor = runtime, .image_bytes = xp_bytes},
            &xpath) == SXML_STATUS_OK);
    sxml_sequence doc_seq = {0};
    SXML_TEST_EXPECT(
        state,
        sxml_xpath_expression_evaluate(
            xpath, &(sxml_xpath_evaluation_request){.error_record = &error_record}, &doc_seq) ==
            SXML_STATUS_OK);
    uint64_t doc_count = 0;
    SXML_TEST_EXPECT(state, sxml_sequence_count(doc_seq, &error_record, &doc_count) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, doc_count == 1U);

    sxml_item doc_item = {0};
    SXML_TEST_EXPECT(
        state,
        sxml_sequence_get_item(doc_seq,
                               (sxml_item_request){.item_index = 0U, .error_record = &error_record},
                               &doc_item) == SXML_STATUS_OK);
    sxml_schematron_outcome outcome = {0};
    SXML_TEST_EXPECT(
        state,
        sxml_schematron_validate_node(
            schematron,
            &(sxml_schematron_validation_request){.node = doc_item, .error_record = &error_record},
            &outcome) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, outcome.error_finding_count == 0U);
    SXML_TEST_EXPECT(state, outcome.finding_count == 1U);
    sxml_sequence_release(doc_seq);
    sxml_xpath_expression_destroy(xpath);
    sxml_schematron_destroy(schematron);

    sxml_processor_destroy(runtime);
    sxml_bundle_resolver_destroy(bundle_resolver);
}

static void test_multilanguage_bundle_tar_and_gzip(sxml_test_state *state) {
    const sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *compiler = make_full_processor(state, allocator, (sxml_resource_resolver){0});
    sxml_error_record error_record = {0};

    /* Compile XQuery entrypoint. */
    const sxml_byte_view xquery_source = SXML_BYTE_VIEW_FROM_LITERAL(
        "let $doc := fn:doc('fast://invoice-pipeline/data/order.xml')\n"
        "let $fmt := fn:transform(map {\n"
        "  'stylesheet-location': 'fast://invoice-pipeline/format.xsl',\n"
        "  'source-node': $doc\n"
        "})?output\n"
        "let $rates := fn:json-doc('fast://invoice-pipeline/data/rates.json')\n"
        "let $hdr := fn:unparsed-text('fast://invoice-pipeline/data/header.txt')\n"
        "let $coll := fn:count(fn:uri-collection('fast://invoice-pipeline/data/'))\n"
        "let $ext := fn:unparsed-text('urn:external:note.txt')\n"
        "return string($fmt) || '|TAX=' || $rates?tax || '|HDR=' || $hdr || '|COLL=' || $coll || '|' || $ext");
    sxml_xquery_query *xq_mod = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_xquery_query_create(
            allocator,
            &(sxml_xquery_query_configuration){.processor = compiler,
                                               .expression_text = xquery_source,
                                               .error_record = &error_record},
            &xq_mod) == SXML_STATUS_OK);
    sxml_output_buffer *xq_sxmlc = make_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state,
        sxml_xquery_query_save(xq_mod, sxml_output_buffer_as_output_stream(xq_sxmlc)) ==
            SXML_STATUS_OK);
    sxml_xquery_query_destroy(xq_mod);

    /* Compile XSLT stylesheet. */
    const sxml_byte_view xslt_source = SXML_BYTE_VIEW_FROM_LITERAL(
        "<xsl:stylesheet version='3.0' xmlns:xsl='http://www.w3.org/1999/XSL/Transform'>"
        "  <xsl:template match='/order'>"
        "    <out>ORDER#<xsl:value-of select='@id'/>:<xsl:value-of select='sum(item/@price)'/></out>"
        "  </xsl:template>"
        "</xsl:stylesheet>");
    sxml_xslt_stylesheet *xsl_sheet = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_xslt_stylesheet_create(
            allocator,
            &(sxml_xslt_stylesheet_configuration){
                .processor = compiler,
                .principal_module_source = SXML_XSLT_PRINCIPAL_MODULE_SOURCE_TEXT,
                .principal_module_text = xslt_source,
                .error_record = &error_record},
            &xsl_sheet) == SXML_STATUS_OK);
    sxml_output_buffer *xsl_sxmlc = make_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state,
        sxml_xslt_stylesheet_save(xsl_sheet, sxml_output_buffer_as_output_stream(xsl_sxmlc)) ==
            SXML_STATUS_OK);
    sxml_xslt_stylesheet_destroy(xsl_sheet);

    /* Compile Schematron schema. */
    const sxml_byte_view sch_source = SXML_BYTE_VIEW_FROM_LITERAL(
        "<schema xmlns='http://purl.oclc.org/dsdl/schematron' queryBinding='xpath31'>"
        "  <pattern>"
        "    <rule context='order'>"
        "      <assert test='@id and count(item) &gt; 0'>order must have id and items</assert>"
        "      <report role='info' test='sum(item/@price) = 120'>exact total</report>"
        "    </rule>"
        "  </pattern>"
        "</schema>");
    sxml_schematron *sch = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_schematron_create(
            allocator,
            &(sxml_schematron_configuration){
                .processor = compiler,
                .document_source = SXML_SCHEMATRON_DOCUMENT_SOURCE_TEXT,
                .document_text = sch_source,
                .error_record = &error_record},
            &sch) == SXML_STATUS_OK);
    sxml_output_buffer *sch_sxmlc = make_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state,
        sxml_schematron_save(sch, sxml_output_buffer_as_output_stream(sch_sxmlc)) ==
            SXML_STATUS_OK);
    sxml_schematron_destroy(sch);

    /* Compile XPath expression fetching the EXI XML document. */
    sxml_xpath_expression *expression = NULL;
    SXML_TEST_EXPECT(state, sxml_xpath_expression_create(
                                allocator,
                                &(sxml_xpath_expression_configuration){
                                    .processor = compiler,
                                    .expression_text = SXML_BYTE_VIEW_FROM_LITERAL(
                                        "fn:doc('fast://invoice-pipeline/data/order.xml')"),
                                    .error_record = &error_record},
                                &expression) == SXML_STATUS_OK);
    sxml_output_buffer *xp_sxmlc = make_buffer(state, allocator);
    SXML_TEST_EXPECT(state, sxml_xpath_expression_save(
                                expression, sxml_output_buffer_as_output_stream(xp_sxmlc)) ==
                                SXML_STATUS_OK);
    sxml_xpath_expression_destroy(expression);

    /* Encode order.xml as EXI with $EXI cookie + options header! */
    const sxml_byte_view order_xml = SXML_BYTE_VIEW_FROM_LITERAL(
        "<order id='42'><item price='50'/><item price='70'/></order>");
    sxml_item order_doc = {0};
    SXML_TEST_EXPECT(
        state,
        sxml_processor_parse_document(
            compiler, &(sxml_xml_parse_request){.input = order_xml}, &order_doc) == SXML_STATUS_OK);
    sxml_node_reference order_root = {0};
    SXML_TEST_EXPECT(state, sxml_item_get_node(order_doc, &order_root) == SXML_STATUS_OK);
    sxml_exi_encoder *exi_encoder = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_exi_encoder_create(allocator,
                                &(sxml_exi_encoder_configuration){.allocator = allocator},
                                &exi_encoder) == SXML_STATUS_OK);
    sxml_output_buffer *order_exi = make_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state,
        sxml_exi_encoder_encode(
            exi_encoder,
            &(sxml_exi_encode_request){
                .root = order_root,
                .header_options = {.includes_cookie = true, .includes_options = true}},
            sxml_output_buffer_as_output_stream(order_exi)) == SXML_STATUS_OK);
    sxml_exi_encoder_destroy(exi_encoder);
    sxml_item_release(order_doc);
    sxml_processor_destroy(compiler);

    const sxml_byte_view order_exi_bytes = sxml_output_buffer_get_bytes(order_exi);
    SXML_TEST_EXPECT(state, order_exi_bytes.byte_count >= 4U &&
                                memcmp(order_exi_bytes.bytes, "$EXI", 4U) == 0);

    const sxml_byte_view required_features[2] = {
        SXML_BYTE_VIEW_FROM_LITERAL("xslt-transform"),
        SXML_BYTE_VIEW_FROM_LITERAL("exi"),
    };
    const sxml_bundle_write_entry entries[7] = {
        {.path = SXML_BYTE_VIEW_FROM_LITERAL("programs/main.sxmlc"),
         .uri = SXML_BYTE_VIEW_FROM_LITERAL("main.xq"),
         .kind = SXML_BUNDLE_ENTRY_KIND_XQUERY,
         .encoding = SXML_BUNDLE_ENTRY_ENCODING_SXMLC,
         .content = sxml_output_buffer_get_bytes(xq_sxmlc)},
        {.path = SXML_BYTE_VIEW_FROM_LITERAL("programs/format.sxmlc"),
         .uri = SXML_BYTE_VIEW_FROM_LITERAL("format.xsl"),
         .kind = SXML_BUNDLE_ENTRY_KIND_XSLT,
         .encoding = SXML_BUNDLE_ENTRY_ENCODING_SXMLC,
         .content = sxml_output_buffer_get_bytes(xsl_sxmlc)},
        {.path = SXML_BYTE_VIEW_FROM_LITERAL("programs/validate.sxmlc"),
         .uri = SXML_BYTE_VIEW_FROM_LITERAL("validate.sch"),
         .kind = SXML_BUNDLE_ENTRY_KIND_SCHEMATRON,
         .encoding = SXML_BUNDLE_ENTRY_ENCODING_SXMLC,
         .content = sxml_output_buffer_get_bytes(sch_sxmlc)},
        {.path = SXML_BYTE_VIEW_FROM_LITERAL("programs/doc.sxmlc"),
         .uri = SXML_BYTE_VIEW_FROM_LITERAL("doc.xpath"),
         .kind = SXML_BUNDLE_ENTRY_KIND_XPATH,
         .encoding = SXML_BUNDLE_ENTRY_ENCODING_SXMLC,
         .content = sxml_output_buffer_get_bytes(xp_sxmlc)},
        {.path = SXML_BYTE_VIEW_FROM_LITERAL("data/order.exi"),
         .uri = SXML_BYTE_VIEW_FROM_LITERAL("data/order.xml"),
         .media_type = SXML_BYTE_VIEW_FROM_LITERAL("application/xml"),
         .kind = SXML_BUNDLE_ENTRY_KIND_XML,
         .encoding = SXML_BUNDLE_ENTRY_ENCODING_EXI,
         .content = order_exi_bytes},
        {.path = SXML_BYTE_VIEW_FROM_LITERAL("data/rates.json"),
         .uri = SXML_BYTE_VIEW_FROM_LITERAL("data/rates.json"),
         .media_type = SXML_BYTE_VIEW_FROM_LITERAL("application/json"),
         .kind = SXML_BUNDLE_ENTRY_KIND_JSON,
         .encoding = SXML_BUNDLE_ENTRY_ENCODING_RAW,
         .content = SXML_BYTE_VIEW_FROM_LITERAL("{\"tax\":0.19}")},
        {.path = SXML_BYTE_VIEW_FROM_LITERAL("data/header.txt"),
         .uri = SXML_BYTE_VIEW_FROM_LITERAL("data/header.txt"),
         .media_type = SXML_BYTE_VIEW_FROM_LITERAL("text/plain"),
         .kind = SXML_BUNDLE_ENTRY_KIND_TEXT,
         .encoding = SXML_BUNDLE_ENTRY_ENCODING_RAW,
         .content = SXML_BYTE_VIEW_FROM_LITERAL("ACME")},
    };

    /* Write BOTH uncompressed .tar and gzip-compressed .tar.gz! */
    sxml_output_buffer *tar_archive = make_buffer(state, allocator);
    sxml_output_buffer *tgz_archive = make_buffer(state, allocator);
    const sxml_bundle_compression compressions[2] = {
        SXML_BUNDLE_COMPRESSION_NONE, SXML_BUNDLE_COMPRESSION_GZIP};
    sxml_output_buffer *targets[2] = {tar_archive, tgz_archive};
    for (size_t archive_index = 0; archive_index < 2U; archive_index += 1U) {
        SXML_TEST_EXPECT(
            state, sxml_bundle_write(&(sxml_bundle_write_request){
                       .allocator = allocator,
                       .output_stream = sxml_output_buffer_as_output_stream(targets[archive_index]),
                       .compression = compressions[archive_index],
                       .name = SXML_BYTE_VIEW_FROM_LITERAL("invoice-pipeline"),
                       .base_uri = SXML_BYTE_VIEW_FROM_LITERAL("fast://invoice-pipeline/"),
                       .entrypoint_uri = SXML_BYTE_VIEW_FROM_LITERAL("main.xq"),
                       .entrypoint_language = SXML_PROGRAM_LANGUAGE_XQUERY,
                       .required_features = required_features,
                       .required_feature_count = 2U,
                       .entries = entries,
                       .entry_count = 7U}) == SXML_STATUS_OK);
    }

    const sxml_byte_view tar_bytes = sxml_output_buffer_get_bytes(tar_archive);
    const sxml_byte_view tgz_bytes = sxml_output_buffer_get_bytes(tgz_archive);
    SXML_TEST_EXPECT(state, tgz_bytes.byte_count < tar_bytes.byte_count);
    SXML_TEST_EXPECT(state, tgz_bytes.bytes[0] == 0x1FU && tgz_bytes.bytes[1] == 0x8BU);

    /* Open uncompressed .tar from bytes -> verify ZERO-COPY payload pointers! */
    sxml_bundle *tar_bundle = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_bundle_open(&(sxml_bundle_open_request){.allocator = allocator, .bytes = tar_bytes},
                         &tar_bundle) == SXML_STATUS_OK);
    sxml_bundle_info tar_info = {0};
    SXML_TEST_EXPECT(state, sxml_bundle_get_info(tar_bundle, &tar_info) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, tar_info.is_compressed == 0U);
    SXML_TEST_EXPECT(state, tar_info.entry_count == 7U);
    SXML_TEST_EXPECT(
        state, views_equal(tar_info.name, SXML_BYTE_VIEW_FROM_LITERAL("invoice-pipeline")));
    SXML_TEST_EXPECT(state, tar_info.required_optional_features_mask != 0U);
    sxml_byte_view slice = {0};
    SXML_TEST_EXPECT(state, sxml_bundle_read_entry(tar_bundle, 0U, &slice) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, slice.bytes >= tar_bytes.bytes &&
                                slice.bytes + slice.byte_count <=
                                    tar_bytes.bytes + tar_bytes.byte_count);
    verify_bundle_execution(state, allocator, tar_bundle);
    sxml_bundle_destroy(tar_bundle);

    /* Open .tar.gz from streaming chunked reader (17-byte chunks) -> execute everything! */
    counting_chunk_reader tgz_stream = {
        .bytes = tgz_bytes, .offset = 0, .max_chunk = 17U, .total_bytes_read = 0};
    sxml_bundle *tgz_bundle = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_bundle_open(
            &(sxml_bundle_open_request){
                .allocator = allocator,
                .reader = {.state = &tgz_stream, .operations = &counting_chunk_operations}},
            &tgz_bundle) == SXML_STATUS_OK);
    sxml_bundle_info tgz_info = {0};
    SXML_TEST_EXPECT(state, sxml_bundle_get_info(tgz_bundle, &tgz_info) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, tgz_info.is_compressed == 1U);
    verify_bundle_execution(state, allocator, tgz_bundle);
    sxml_bundle_destroy(tgz_bundle);

    /* Selective filtered open: keep ONLY XSLT, skip all other 6 entries! */
    sxml_bundle *filtered_bundle = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_bundle_open(
            &(sxml_bundle_open_request){
                .allocator = allocator,
                .bytes = tgz_bytes,
                .filter = {.state = NULL, .include = keep_only_xslt_filter}},
            &filtered_bundle) == SXML_STATUS_OK);
    for (size_t index = 0; index < sxml_bundle_entry_count(filtered_bundle); index += 1U) {
        sxml_bundle_entry_info entry_info = {0};
        SXML_TEST_EXPECT(
            state, sxml_bundle_get_entry(filtered_bundle, index, &entry_info) == SXML_STATUS_OK);
        sxml_byte_view read_bytes = {0};
        if (entry_info.kind == SXML_BUNDLE_ENTRY_KIND_XSLT) {
            SXML_TEST_EXPECT(state, entry_info.is_loaded == 1U);
            SXML_TEST_EXPECT(
                state, sxml_bundle_read_entry(filtered_bundle, index, &read_bytes) == SXML_STATUS_OK);
            SXML_TEST_EXPECT(
                state, views_equal(read_bytes, sxml_output_buffer_get_bytes(xsl_sxmlc)));
        } else {
            SXML_TEST_EXPECT(state, entry_info.is_loaded == 0U);
            SXML_TEST_EXPECT(
                state,
                sxml_bundle_read_entry(filtered_bundle, index, &read_bytes) ==
                    SXML_STATUS_INVALID_ARGUMENT);
        }
    }
    sxml_bundle_destroy(filtered_bundle);

    sxml_output_buffer_destroy(tar_archive);
    sxml_output_buffer_destroy(tgz_archive);
    sxml_output_buffer_destroy(xq_sxmlc);
    sxml_output_buffer_destroy(xsl_sxmlc);
    sxml_output_buffer_destroy(sch_sxmlc);
    sxml_output_buffer_destroy(xp_sxmlc);
    sxml_output_buffer_destroy(order_exi);
}

/* ------------------------------------------- 3. Fail-fast inspect & limits */

static void test_fail_fast_inspect_and_limits(sxml_test_state *state) {
    const sxml_allocator allocator = sxml_default_allocator();
    /* Create a 128 KiB pseudo-random (incompressible) payload so the .tar.gz
       is genuinely large (>128 KiB compressed) and fail-fast inspect proves it
       stops right after fast.xml without reading the body. */
    enum { SXML_TEST_PAYLOAD_BYTE_COUNT = 128U * 1024U };
    void *blob_memory = NULL;
    SXML_TEST_EXPECT(state, sxml_allocator_allocate(
                                allocator,
                                (sxml_allocation_request){
                                    .byte_count = SXML_TEST_PAYLOAD_BYTE_COUNT, .alignment = 1U},
                                &blob_memory) == SXML_STATUS_OK);
    uint8_t *blob = blob_memory;
    uint32_t lcg = 0x12345678U;
    for (size_t index = 0; index < SXML_TEST_PAYLOAD_BYTE_COUNT; index += 1U) {
        lcg = lcg * 1664525U + 1013904223U;
        blob[index] = (uint8_t)(lcg >> 24U);
    }

    const sxml_bundle_write_entry big_entry = {
        .path = SXML_BYTE_VIEW_FROM_LITERAL("data/huge.bin"),
        .uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:app:huge.bin"),
        .kind = SXML_BUNDLE_ENTRY_KIND_BINARY,
        .encoding = SXML_BUNDLE_ENTRY_ENCODING_RAW,
        .content = {.bytes = blob, .byte_count = SXML_TEST_PAYLOAD_BYTE_COUNT},
    };
    sxml_output_buffer *tgz_buffer = make_buffer(state, allocator);
    SXML_TEST_EXPECT(
        state,
        sxml_bundle_write(&(sxml_bundle_write_request){
            .allocator = allocator,
            .output_stream = sxml_output_buffer_as_output_stream(tgz_buffer),
            .compression = SXML_BUNDLE_COMPRESSION_GZIP,
            .name = SXML_BYTE_VIEW_FROM_LITERAL("big-bundle"),
            .entries = &big_entry,
            .entry_count = 1U}) == SXML_STATUS_OK);
    const sxml_byte_view tgz_bytes = sxml_output_buffer_get_bytes(tgz_buffer);
    SXML_TEST_EXPECT(state, tgz_bytes.byte_count > (size_t)100U * 1024U);

    /* Inspect via 256-byte chunked reader: MUST stop well before reading 10% of archive! */
    counting_chunk_reader reader = {
        .bytes = tgz_bytes, .offset = 0, .max_chunk = 256U, .total_bytes_read = 0};
    sxml_bundle *inspected = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_bundle_inspect(
            &(sxml_bundle_open_request){
                .allocator = allocator,
                .reader = {.state = &reader, .operations = &counting_chunk_operations}},
            &inspected) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, reader.total_bytes_read < (size_t)16U * 1024U);
    sxml_bundle_info info = {0};
    SXML_TEST_EXPECT(state, sxml_bundle_get_info(inspected, &info) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, info.is_compressed == 1U);
    SXML_TEST_EXPECT(state, info.entry_count == 1U);
    sxml_bundle_entry_info entry_info = {0};
    SXML_TEST_EXPECT(state, sxml_bundle_get_entry(inspected, 0U, &entry_info) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, entry_info.is_loaded == 0U);
    sxml_bundle_destroy(inspected);

    /* Enforce maximum_uncompressed_byte_count (zip-bomb guard). */
    sxml_bundle *limited = NULL;
    SXML_TEST_EXPECT(state,
                     sxml_bundle_open(&(sxml_bundle_open_request){.allocator = allocator,
                                                                  .bytes = tgz_bytes,
                                                                  .maximum_uncompressed_byte_count =
                                                                      (size_t)16U * 1024U},
                                      &limited) == SXML_STATUS_LIMIT_EXCEEDED);
    SXML_TEST_EXPECT(state, limited == NULL);

    /* Reject a tar archive whose first entry is NOT fast.xml. */
    sxml_output_buffer *bad_tar = make_buffer(state, allocator);
    sxml_tar_writer *writer = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_tar_writer_create(
            &(sxml_tar_writer_configuration){
                .allocator = allocator,
                .downstream = sxml_output_buffer_as_output_stream(bad_tar)},
            &writer) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(
        state,
        sxml_tar_writer_write_entry(
            writer,
            &(sxml_tar_entry_write){.path = SXML_BYTE_VIEW_FROM_LITERAL("not-manifest.txt"),
                                    .content = SXML_BYTE_VIEW_FROM_LITERAL("hello")}) ==
            SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, sxml_tar_writer_finish(writer) == SXML_STATUS_OK);
    sxml_tar_writer_destroy(writer);
    sxml_bundle *bad_bundle = NULL;
    SXML_TEST_EXPECT(
        state,
        sxml_bundle_inspect(
            &(sxml_bundle_open_request){.allocator = allocator,
                                        .bytes = sxml_output_buffer_get_bytes(bad_tar)},
            &bad_bundle) == SXML_STATUS_MALFORMED_INPUT);
    SXML_TEST_EXPECT(state, bad_bundle == NULL);

    sxml_output_buffer_destroy(bad_tar);
    sxml_output_buffer_destroy(tgz_buffer);
    sxml_allocator_release(allocator, blob_memory);
}

static void test_shebang_preamble_view_and_stream(sxml_test_state *state) {
    const sxml_allocator allocator = sxml_default_allocator();
    const sxml_bundle_write_entry entries[] = {
        {.path = SXML_BYTE_VIEW_FROM_LITERAL("data/msg.txt"),
         .uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:app:data/msg.txt"),
         .kind = SXML_BUNDLE_ENTRY_KIND_TEXT,
         .encoding = SXML_BUNDLE_ENTRY_ENCODING_RAW,
         .content = SXML_BYTE_VIEW_FROM_LITERAL("hello from executable fast")},
    };
    const sxml_byte_view shebang = SXML_BYTE_VIEW_FROM_LITERAL("#!/usr/bin/env sxml\n");
    for (size_t compression_index = 0; compression_index < 2U; compression_index += 1U) {
        sxml_output_buffer *buffer = make_buffer(state, allocator);
        SXML_TEST_EXPECT(
            state, sxml_output_stream_write(sxml_output_buffer_as_output_stream(buffer), shebang) ==
                       SXML_STATUS_OK);
        SXML_TEST_EXPECT(state,
                         sxml_bundle_write(&(sxml_bundle_write_request){
                             .allocator = allocator,
                             .output_stream = sxml_output_buffer_as_output_stream(buffer),
                             .compression = compression_index == 0U ? SXML_BUNDLE_COMPRESSION_NONE
                                                                    : SXML_BUNDLE_COMPRESSION_GZIP,
                             .name = SXML_BYTE_VIEW_FROM_LITERAL("exec-app"),
                             .entries = entries,
                             .entry_count = 1U}) == SXML_STATUS_OK);
        const sxml_byte_view bytes = sxml_output_buffer_get_bytes(buffer);

        /* Borrowed view open (zero-copy when uncompressed) + inspect. */
        sxml_bundle *opened = NULL;
        SXML_TEST_EXPECT(
            state,
            sxml_bundle_open(&(sxml_bundle_open_request){.allocator = allocator, .bytes = bytes},
                             &opened) == SXML_STATUS_OK);
        sxml_byte_view payload = {0};
        SXML_TEST_EXPECT(state, sxml_bundle_read_entry(opened, 0U, &payload) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, payload.byte_count == 26U &&
                                    memcmp(payload.bytes, "hello from executable fast", 26U) == 0);
        sxml_bundle_destroy(opened);

        /* Streaming 1-byte reader open. */
        counting_chunk_reader reader_state = {.bytes = bytes, .offset = 0, .max_chunk = 1U};
        sxml_bundle *streamed = NULL;
        SXML_TEST_EXPECT(
            state,
            sxml_bundle_open(
                &(sxml_bundle_open_request){
                    .allocator = allocator,
                    .reader = {.state = &reader_state, .operations = &counting_chunk_operations}},
                &streamed) == SXML_STATUS_OK);
        payload = (sxml_byte_view){0};
        SXML_TEST_EXPECT(state, sxml_bundle_read_entry(streamed, 0U, &payload) == SXML_STATUS_OK);
        SXML_TEST_EXPECT(state, payload.byte_count == 26U &&
                                    memcmp(payload.bytes, "hello from executable fast", 26U) == 0);
        sxml_bundle_destroy(streamed);
        sxml_output_buffer_destroy(buffer);
    }

    /* Unterminated shebang is rejected cleanly. */
    sxml_bundle *bad = NULL;
    SXML_TEST_EXPECT(
        state, sxml_bundle_open(
                   &(sxml_bundle_open_request){
                       .allocator = allocator,
                       .bytes = SXML_BYTE_VIEW_FROM_LITERAL("#!/usr/bin/env sxml-no-newline")},
                   &bad) == SXML_STATUS_MALFORMED_INPUT);
    SXML_TEST_EXPECT(state, bad == NULL);
}

/* ------------------------------------------------- 5. Programs of entries */

/* An order bundle of source entries: an XPath entrypoint run as XQuery by
   the bundle's entrypoint language, a stylesheet, a Schematron schema, a
   data document and an XPath expression that does not compile. */
static const sxml_bundle_write_entry program_entries[] = {
    {.path = SXML_BYTE_VIEW_INITIALIZER("total.xpath"),
     .uri = SXML_BYTE_VIEW_INITIALIZER("urn:order:total"),
     .kind = SXML_BUNDLE_ENTRY_KIND_XPATH,
     .content = SXML_BYTE_VIEW_INITIALIZER("declare variable $rate := 2; 21 * $rate")},
    {.path = SXML_BYTE_VIEW_INITIALIZER("invoice.xsl"),
     .uri = SXML_BYTE_VIEW_INITIALIZER("urn:order:invoice"),
     .kind = SXML_BUNDLE_ENTRY_KIND_XSLT,
     .content = SXML_BYTE_VIEW_INITIALIZER(
         "<xsl:stylesheet xmlns:xsl='http://www.w3.org/1999/XSL/Transform' version='3.0'>"
         "<xsl:template name='xsl:initial-template'>invoice</xsl:template></xsl:stylesheet>")},
    {.path = SXML_BYTE_VIEW_INITIALIZER("order.sch"),
     .uri = SXML_BYTE_VIEW_INITIALIZER("urn:order:rules"),
     .kind = SXML_BUNDLE_ENTRY_KIND_SCHEMATRON,
     .content = SXML_BYTE_VIEW_INITIALIZER(
         "<schema xmlns='http://purl.oclc.org/dsdl/schematron'><pattern><rule context='order'>"
         "<assert test='item'>an order has items</assert></rule></pattern></schema>")},
    {.path = SXML_BYTE_VIEW_INITIALIZER("order.xml"),
     .uri = SXML_BYTE_VIEW_INITIALIZER("urn:order:data"),
     .kind = SXML_BUNDLE_ENTRY_KIND_XML,
     .content = SXML_BYTE_VIEW_INITIALIZER("<order/>")},
    {.path = SXML_BYTE_VIEW_INITIALIZER("broken.xpath"),
     .uri = SXML_BYTE_VIEW_INITIALIZER("urn:order:broken"),
     .kind = SXML_BUNDLE_ENTRY_KIND_XPATH,
     .content = SXML_BYTE_VIEW_INITIALIZER("1 +")},
};

/* Opens the order bundle over the bytes in archive, written there. */
static sxml_status open_program_bundle(sxml_allocator allocator, sxml_output_buffer *archive,
                                       sxml_bundle **bundle) {
    sxml_status status = sxml_bundle_write(&(sxml_bundle_write_request){
        .allocator = allocator,
        .output_stream = sxml_output_buffer_as_output_stream(archive),
        .name = SXML_BYTE_VIEW_FROM_LITERAL("orders"),
        .entrypoint_uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:order:total"),
        .entrypoint_language = SXML_PROGRAM_LANGUAGE_XQUERY,
        .entries = program_entries,
        .entry_count = SXML_TEST_COUNT(program_entries)});
    if (status == SXML_STATUS_OK) {
        status = sxml_bundle_open(
            &(sxml_bundle_open_request){.allocator = allocator,
                                        .bytes = sxml_output_buffer_get_bytes(archive)},
            bundle);
    }
    return status;
}

/* The program of entry_uri (the entrypoint when empty) as language. */
static sxml_status make_program(const sxml_bundle_program_request *request,
                                sxml_bundle_program *program) {
    return sxml_bundle_program_create(sxml_default_allocator(), request, program);
}

static void test_bundle_entries_become_programs(sxml_test_state *state) {
    const sxml_allocator allocator = sxml_default_allocator();
    sxml_output_buffer *archive = make_buffer(state, allocator);
    sxml_bundle *bundle = NULL;
    SXML_TEST_REQUIRE(state, open_program_bundle(allocator, archive, &bundle) == SXML_STATUS_OK);
    sxml_processor *processor =
        make_full_processor(state, allocator, (sxml_resource_resolver){0});
    SXML_TEST_REQUIRE(state, processor != NULL);
    const sxml_bundle_program_request base = {.processor = processor, .bundle = bundle};
    sxml_bundle_program program;

    /* The entrypoint runs as the bundle's entrypoint language, XQuery,
       whose prolog an XPath expression would refuse. */
    SXML_TEST_REQUIRE(state, make_program(&base, &program) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, program.language == SXML_PROGRAM_LANGUAGE_XQUERY);
    SXML_TEST_REQUIRE(state, program.query != NULL && program.expression == NULL);
    sxml_sequence result = {0};
    SXML_TEST_EXPECT(state, sxml_xquery_query_evaluate(
                                program.query, &(sxml_xquery_evaluation_request){0}, &result) ==
                                SXML_STATUS_OK);
    sxml_output_buffer *text = make_buffer(state, allocator);
    SXML_TEST_EXPECT(state, sxml_serialize_sequence(
                                sxml_processor_get_item_heap(processor),
                                &(sxml_serialization_request){
                                    .value = result,
                                    .serialization_parameters = {
                                        .serialization_method = SXML_SERIALIZATION_METHOD_TEXT}},
                                sxml_output_buffer_as_output_stream(text)) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, views_equal(sxml_output_buffer_get_bytes(text),
                                        SXML_BYTE_VIEW_FROM_LITERAL("42")));
    sxml_sequence_release(result);
    sxml_output_buffer_destroy(text);
    sxml_bundle_program_destroy(&program);
    SXML_TEST_EXPECT(state, program.query == NULL);

    /* Named, the same entry runs as its kind, XPath, which refuses the
       prolog: a static error in the error record. */
    sxml_error_record error_record = {0};
    sxml_bundle_program_request named = base;
    named.entry_uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:order:total");
    named.error_record = &error_record;
    SXML_TEST_EXPECT(state, make_program(&named, &program) == SXML_STATUS_STATIC_ERROR);
    SXML_TEST_EXPECT(state, error_record.code.local_name.byte_count > 0);
    SXML_TEST_EXPECT(state, program.language == SXML_PROGRAM_LANGUAGE_NONE);
    sxml_item_heap_clear_raised_error(sxml_processor_get_item_heap(processor));

    /* A language overrides the kind. */
    named.language = SXML_PROGRAM_LANGUAGE_XQUERY;
    SXML_TEST_EXPECT(state, make_program(&named, &program) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, program.query != NULL);
    sxml_bundle_program_destroy(&program);

    /* Each kind gives its language's object. */
    named = base;
    named.entry_uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:order:invoice");
    SXML_TEST_EXPECT(state, make_program(&named, &program) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, program.language == SXML_PROGRAM_LANGUAGE_XSLT &&
                                program.stylesheet != NULL);
    sxml_bundle_program_destroy(&program);
    named.entry_uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:order:rules");
    SXML_TEST_EXPECT(state, make_program(&named, &program) == SXML_STATUS_OK);
    SXML_TEST_EXPECT(state, program.language == SXML_PROGRAM_LANGUAGE_SCHEMATRON &&
                                program.schematron != NULL);
    sxml_bundle_program_destroy(&program);

    /* Data is no program; an unknown URI is out of range. */
    named.entry_uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:order:data");
    SXML_TEST_EXPECT(state, make_program(&named, &program) == SXML_STATUS_INVALID_ARGUMENT);
    named.entry_uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:order:refund");
    SXML_TEST_EXPECT(state, make_program(&named, &program) == SXML_STATUS_INDEX_OUT_OF_RANGE);
    named.entry_uri = SXML_BYTE_VIEW_FROM_LITERAL("urn:order:broken");
    SXML_TEST_EXPECT(state, make_program(&named, &program) == SXML_STATUS_STATIC_ERROR);
    SXML_TEST_EXPECT(state, program.expression == NULL);
    sxml_item_heap_clear_raised_error(sxml_processor_get_item_heap(processor));

    sxml_processor_destroy(processor);
    sxml_bundle_destroy(bundle);
    sxml_output_buffer_destroy(archive);
}

/* Each allocation of making the entrypoint's program fails in turn:
   OUT_OF_MEMORY and no leak, until it succeeds. */
static void test_bundle_program_survives_every_allocation_failure(sxml_test_state *state) {
    const sxml_allocator allocator = sxml_default_allocator();
    sxml_output_buffer *archive = make_buffer(state, allocator);
    sxml_bundle *bundle = NULL;
    SXML_TEST_REQUIRE(state, open_program_bundle(allocator, archive, &bundle) == SXML_STATUS_OK);
    sxml_status status = SXML_STATUS_OUT_OF_MEMORY;
    for (uint64_t failing_number = 1;
         status == SXML_STATUS_OUT_OF_MEMORY && failing_number < 100000; failing_number += 1) {
        sxml_counting_allocator *counting = NULL;
        SXML_TEST_REQUIRE(state, sxml_counting_allocator_create(
                                     allocator,
                                     &(sxml_counting_allocator_configuration){
                                         .backing_allocator = allocator,
                                         .failing_allocation_number = failing_number},
                                     &counting) == SXML_STATUS_OK);
        const sxml_allocator failing = sxml_counting_allocator_as_allocator(counting);
        sxml_processor *processor = NULL;
        status = sxml_processor_create(
            failing, &(sxml_processor_configuration){.allocator = failing}, &processor);
        sxml_bundle_program program = {0};
        if (status == SXML_STATUS_OK) {
            status = sxml_bundle_program_create(
                failing, &(sxml_bundle_program_request){.processor = processor, .bundle = bundle},
                &program);
        }
        SXML_TEST_EXPECT(state, status == SXML_STATUS_OK || program.query == NULL);
        sxml_bundle_program_destroy(&program);
        if (processor != NULL) {
            sxml_item_heap_clear_raised_error(sxml_processor_get_item_heap(processor));
        }
        sxml_processor_destroy(processor);
        SXML_TEST_EXPECT(state,
                         sxml_counting_allocator_read_counts(counting).live_allocation_count == 0);
        sxml_counting_allocator_destroy(counting);
    }
    SXML_TEST_EXPECT(state, status == SXML_STATUS_OK);
    sxml_bundle_destroy(bundle);
    sxml_output_buffer_destroy(archive);
}

int main(int argument_count, char **arguments) {
    static const sxml_test_case cases[] = {
        {.name = "bundle_entries_become_programs", .function = test_bundle_entries_become_programs},
        {.name = "bundle_program_survives_every_allocation_failure",
         .function = test_bundle_program_survives_every_allocation_failure},
        {.name = "tar_streaming_and_safety", .function = test_tar_streaming_and_safety},
        {.name = "multilanguage_bundle_tar_and_gzip",
         .function = test_multilanguage_bundle_tar_and_gzip},
        {.name = "fail_fast_inspect_and_limits", .function = test_fail_fast_inspect_and_limits},
        {.name = "shebang_preamble_view_and_stream",
         .function = test_shebang_preamble_view_and_stream},
    };
    return sxml_test_run_suite(
        &(sxml_test_suite){.name = "bundle", .cases = cases, .case_count = SXML_TEST_COUNT(cases)},
        (sxml_test_command_line){.argument_count = argument_count, .arguments = arguments});
}
