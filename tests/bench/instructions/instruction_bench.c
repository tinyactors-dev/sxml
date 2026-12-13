#include "bench.h"
#include "sxml/schema.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <valgrind/callgrind.h>

enum { NODE_COUNT = 4095, CHAIN_NODE_COUNT = 511 };

void measure_graph_control(bench *host, sxml_sequence edges,
                           const char *mode, unsigned repeats, uint64_t expected);
void measure_xml_control(bench *host, sxml_sequence document,
                          bool use_attribute_text, unsigned repeats);

static bool graph_control(const char *workload) {
    return strcmp(workload, "graph-fused-scan") == 0 ||
           strcmp(workload, "graph-fused-xdm") == 0 ||
           strcmp(workload, "graph-dense-lookup") == 0 ||
           strcmp(workload, "graph-dense-seen") == 0 ||
           strcmp(workload, "graph-bulk-snapshots") == 0 ||
           strcmp(workload, "graph-packed") == 0 ||
           strcmp(workload, "graph-pack-on-entry") == 0;
}

static bool xml_control(const char *workload) {
    return strcmp(workload, "xml-fused-xdm") == 0 ||
           strcmp(workload, "xml-fused-text") == 0;
}

static const char audit[] =
    "declare function local:audit($node, $inherited) {"
    "  let $policy := xs:integer($node/@policy)"
    "  let $allowed := if ($policy eq 0) then $inherited else $policy eq 2"
    "  let $bytes := if ($allowed) then xs:integer($node/@bytes) else 0"
    "  return $bytes + sum(for $child in $node/n return local:audit($child, $allowed))"
    "}; local:audit(/n, false())";

static const char adjacency[] =
    "array { for $v in /graph/v"
    " return array { tokenize(string($v/@to), ' ') ! xs:integer(.) } }";

static const char graph[] =
    "declare variable $graph external;"
    "declare function local:walk($frontier, $seen, $weight, $score) {"
    "  if (empty($frontier)) then $score else"
    "    let $next := distinct-values("
    "      for $id in $frontier for $dep in $graph($id)?*"
    "      where not(map:contains($seen, $dep)) return $dep)"
    "    let $entries := for $id in $next return map:entry($id, true())"
    "    let $visited := map:merge(($seen, $entries))"
    "    let $cost := sum(for $id in $next return $id * $weight)"
    "    return local:walk($next, $visited, $weight + 1, $score + $cost)"
    "}; local:walk(1, map { 1: true() }, 2, 1)";

static const char stylesheet[] =
    "<xsl:stylesheet version='4.0' xmlns:xsl='http://www.w3.org/1999/XSL/Transform'>"
    " <xsl:template match='/'><index><xsl:apply-templates/></index></xsl:template>"
    " <xsl:template match='n[n]'><directory><xsl:apply-templates/></directory></xsl:template>"
    " <xsl:template match='n[not(n)][@policy = 2]' priority='2'>"
    "   <file bytes='{@bytes}' access='allow'/></xsl:template>"
    " <xsl:template match='n[not(n)][@policy = 1]' priority='2'>"
    "   <file bytes='{@bytes}' access='deny'/></xsl:template>"
    " <xsl:template match='n[not(n)]'><file bytes='{@bytes}'/></xsl:template>"
    "</xsl:stylesheet>";

static const char schema_text[] =
    "<xs:schema xmlns:xs='http://www.w3.org/2001/XMLSchema'>"
    " <xs:element name='inventory'><xs:complexType><xs:sequence>"
    "  <xs:element name='entry' maxOccurs='unbounded'><xs:complexType>"
    "   <xs:attribute name='units' type='xs:positiveInteger' use='required'/>"
    "   <xs:attribute name='reserved' type='xs:nonNegativeInteger' use='required'/>"
    "   <xs:attribute name='available' type='xs:nonNegativeInteger' use='required'/>"
    "   <xs:assert test='@reserved le @units and @available eq @units - @reserved'/>"
    "  </xs:complexType></xs:element>"
    " </xs:sequence></xs:complexType></xs:element>"
    "</xs:schema>";

static void tree_node(FILE *file, unsigned position, unsigned level, unsigned *next_id) {
    if (position > NODE_COUNT) {
        return;
    }
    const unsigned id = ++*next_id;
    const unsigned policy = id == 1 ? 2 : id % 17 == 0 ? 1 : id % 23 == 0 ? 2 : 0;
    const unsigned bytes = 2 * position > NODE_COUNT ? (id * 73 + 7 * level) % 4096 + 1 : 0;
    fprintf(file, "<n policy=\"%u\" bytes=\"%u\">", policy, bytes);
    tree_node(file, position * 2, level + 1, next_id);
    tree_node(file, position * 2 + 1, level + 1, next_id);
    fputs("</n>", file);
}

static unsigned jump(unsigned id, unsigned salt, unsigned base, unsigned span) {
    uint32_t mixed = (id + salt) * UINT32_C(0x45d9f3b);
    mixed = (mixed ^ (mixed >> 16)) * UINT32_C(0x45d9f3b);
    return base + (mixed ^ (mixed >> 16)) % span;
}

static void graph_nodes(FILE *file, bool chain) {
    const unsigned count = chain ? CHAIN_NODE_COUNT : NODE_COUNT;
    const unsigned reachable = count * 3 / 4;
    fputs("<graph>", file);
    for (unsigned id = 1; id <= count; ++id) {
        const unsigned base = id <= reachable ? 1 : reachable + 1;
        const unsigned span = id <= reachable ? reachable : count - reachable;
        const unsigned position = id - base;
        if (chain) {
            const unsigned next = position + 1 < span ? id + 1 : id;
            const unsigned previous = position > 0 ? id - 1 : id;
            /* Back edges and self loops do not change shortest distances. */
            fprintf(file, "<v to=\"%u %u %u\"/>", next, previous, id);
            continue;
        }
        const unsigned neighbors[] = {
            base + (position + 1) % span,
            base + (position + span - 1) % span,
            jump(id, 71, base, span), jump(id, 131, base, span),
            jump(id, 227, base, span), id,
        };
        fputs("<v to=\"", file);
        for (size_t i = 0; i < sizeof neighbors / sizeof neighbors[0]; ++i) {
            size_t previous = 0;
            while (previous < i && neighbors[previous] != neighbors[i]) {
                ++previous;
            }
            if (previous == i) {
                fprintf(file, "%s%u", i == 0 ? "" : " ", neighbors[i]);
            }
        }
        fputs("\"/>", file);
    }
    fputs("</graph>", file);
}

static void inventory(FILE *file) {
    fputs("<inventory>", file);
    for (unsigned id = 1; id <= NODE_COUNT; ++id) {
        const unsigned units = id + 5;
        const unsigned reserved = id % 7;
        fprintf(file, "<entry units='%u' reserved='%u' available='%u'/>",
                units, reserved, units - reserved);
    }
    fputs("</inventory>", file);
}

static sxml_sequence input(bench *run, const char *workload, bool chain) {
    FILE *file = tmpfile();
    if (file == NULL) {
        bench_fail(NULL, "Could not open fixture stream");
    }
    if (strcmp(workload, "graph") == 0 || graph_control(workload)) {
        graph_nodes(file, chain);
    } else if (strcmp(workload, "xsd") == 0 || strcmp(workload, "xpath") == 0) {
        inventory(file);
    } else {
        unsigned id = 0;
        tree_node(file, 1, 0, &id);
    }
    const long length = ftell(file);
    if (length <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        bench_fail(NULL, "Could not rewind fixture stream");
    }
    uint8_t *bytes = malloc((size_t)length);
    if (bytes == NULL || fread(bytes, 1, (size_t)length, file) != (size_t)length) {
        bench_fail(NULL, "Could not read fixture stream");
    }
    fclose(file);
    sxml_item document;
    const sxml_status status = sxml_processor_parse_document(
        run->processor,
        &(sxml_xml_parse_request){.input = {.bytes = bytes, .byte_count = (size_t)length},
                                  .diagnostic = &run->error.diagnostic},
        &document);
    free(bytes);
    bench_check(run, status, "Could not parse fixture");
    return sxml_sequence_from_item(document);
}

static sxml_xquery_query *compile(bench *run, sxml_byte_view source) {
    sxml_xquery_query *query = NULL;
    bench_check(run,
                sxml_xquery_query_create(
                    run->allocator,
                    &(sxml_xquery_query_configuration){.processor = run->processor,
                                                       .expression_text = source,
                                                       .error_record = &run->error},
                    &query),
                "Could not compile query");
    return query;
}

static sxml_sequence evaluate(bench *run, const sxml_xquery_query *query,
                              const sxml_xquery_evaluation_request *request) {
    sxml_sequence result;
    bench_check(run, sxml_xquery_query_evaluate(query, request, &result), "Query failed");
    return result;
}

static void verify(bench *run, const sxml_xquery_query *query, sxml_sequence value,
                   const char *expected) {
    const sxml_byte_view output =
        bench_serialize(run, value, sxml_xquery_query_get_serialization_parameters(query));
    if (output.byte_count != strlen(expected) ||
        memcmp(output.bytes, expected, output.byte_count) != 0) {
        fprintf(stderr, "Expected %s, got %.*s\n", expected, (int)output.byte_count, output.bytes);
        exit(EXIT_FAILURE);
    }
}

static sxml_sequence make_adjacency(bench *run, sxml_sequence document) {
    sxml_xquery_query *build = compile(run, TEXT(adjacency));
    const sxml_sequence edges = evaluate(
        run, build,
        &(sxml_xquery_evaluation_request){
            .dynamic_context = {.has_context_value = true, .context_value = document},
            .error_record = &run->error});
    sxml_xquery_query_destroy(build);
    return edges;
}

static void measure_query(bench *run, sxml_sequence document, unsigned repeats, bool use_graph,
                          uint64_t checksum) {
    sxml_xquery_query *query = compile(run, use_graph ? TEXT(graph) : TEXT(audit));
    sxml_xquery_evaluation_request request = {
        .dynamic_context = {.has_context_value = true, .context_value = document},
        .error_record = &run->error};
    sxml_sequence edges = sxml_sequence_empty();
    sxml_variable_binding binding = {.variable_name = bench_name(run, TEXT("graph"))};
    if (use_graph) {
        edges = make_adjacency(run, document);
        binding.value = edges;
        request = (sxml_xquery_evaluation_request){
            .dynamic_context = {.variable_bindings = {.variable_bindings = &binding,
                                                      .variable_binding_count = 1}},
            .error_record = &run->error};
    }
    char expected[32];
    snprintf(expected, sizeof expected, "%" PRIu64, checksum);
    sxml_sequence value = evaluate(run, query, &request);
    verify(run, query, value, expected);
    sxml_sequence_release(value);
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned i = 0; i < repeats; ++i) {
        value = evaluate(run, query, &request);
        sxml_sequence_release(value);
    }
    CALLGRIND_TOGGLE_COLLECT;
    sxml_sequence_release(edges);
    sxml_xquery_query_destroy(query);
    printf("checksum %s\n", expected);
}

static void measure_xpath(bench *run, sxml_sequence document, unsigned repeats) {
    sxml_xpath_expression *query = NULL;
    bench_check(run,
                sxml_xpath_expression_create(
                    run->allocator,
                    &(sxml_xpath_expression_configuration){
                        .processor = run->processor,
                        .expression_text =
                            TEXT("sum(/inventory/entry/@units ! (. cast as xs:integer))"),
                        .error_record = &run->error},
                    &query),
                "Could not compile inventory query");
    const sxml_xpath_evaluation_request request = {
        .dynamic_context = {.has_context_value = true, .context_value = document},
        .error_record = &run->error};
    sxml_sequence value;
    bench_check(run, sxml_xpath_expression_evaluate(query, &request, &value),
                "Could not evaluate inventory query");
    char expected[32];
    const uint64_t total = (uint64_t)NODE_COUNT * (NODE_COUNT + 11) / 2;
    snprintf(expected, sizeof expected, "%" PRIu64, total);
    const sxml_byte_view output = bench_serialize(
        run, value,
        (sxml_serialization_parameters){.serialization_method = SXML_SERIALIZATION_METHOD_ADAPTIVE});
    if (output.byte_count != strlen(expected) || memcmp(output.bytes, expected, output.byte_count) != 0) {
        bench_fail(run, "Unexpected inventory total");
    }
    sxml_sequence_release(value);
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned i = 0; i < repeats; ++i) {
        bench_check(run, sxml_xpath_expression_evaluate(query, &request, &value),
                    "Inventory query failed");
        sxml_sequence_release(value);
    }
    CALLGRIND_TOGGLE_COLLECT;
    sxml_xpath_expression_destroy(query);
    printf("checksum %s\n", expected);
}

static void measure_xslt(bench *run, sxml_sequence document, unsigned repeats) {
    sxml_xslt_stylesheet *sheet = NULL;
    bench_check(run,
                sxml_xslt_stylesheet_create(
                    run->allocator,
                    &(sxml_xslt_stylesheet_configuration){
                        .processor = run->processor,
                        .principal_module_text = TEXT(stylesheet),
                        .principal_module_source = SXML_XSLT_PRINCIPAL_MODULE_SOURCE_TEXT,
                        .error_record = &run->error},
                    &sheet),
                "Could not compile stylesheet");
    sxml_xslt_output_definition definition;
    bench_check(run,
                sxml_xslt_stylesheet_get_output_definition(sheet, (sxml_name_identifier){0},
                                                           &definition),
                "Could not read the output definition");
    sxml_xslt_result_document_collector *collector = NULL;
    bench_check(run,
                sxml_xslt_result_document_collector_create(
                    run->allocator,
                    &(sxml_xslt_result_document_collector_configuration){
                        .allocator = run->allocator,
                        .result_delivery = SXML_XSLT_RESULT_DELIVERY_RAW},
                    &collector),
                "Could not create the result document collector");
    const sxml_xslt_transformation_request request = {
        .dynamic_context = {.has_context_value = true, .context_value = document},
        .output_definition = &definition,
        .output_stream = sxml_output_buffer_as_output_stream(run->output),
        .result_document_handler = sxml_xslt_result_document_collector_as_handler(collector),
        .error_record = &run->error,
        .invocation_kind = SXML_XSLT_INVOCATION_KIND_APPLY_TEMPLATES,
        .result_delivery = SXML_XSLT_RESULT_DELIVERY_RAW,
        .selects_unnamed_mode = true,
    };
    sxml_sequence value;
    bench_check(run, sxml_xslt_stylesheet_transform(sheet, &request, &value),
                "Could not transform fixture");
    sxml_xquery_query *check = compile(run, TEXT(
        "string-join((count(.//directory), count(.//file), sum(.//file/@bytes ! xs:integer(.)),"
        " count(.//file[@access = 'allow']), count(.//file[@access = 'deny'])), ',')"));
    const sxml_sequence checksum = evaluate(
        run, check,
        &(sxml_xquery_evaluation_request){
            .dynamic_context = {.has_context_value = true, .context_value = value},
            .error_record = &run->error});
    const char *expected = "2047,2048,4168704,81,116";
    verify(run, check, checksum, expected);
    sxml_sequence_release(checksum);
    sxml_sequence_release(value);
    sxml_xquery_query_destroy(check);
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned i = 0; i < repeats; ++i) {
        bench_check(run, sxml_xslt_stylesheet_transform(sheet, &request, &value), "Transform failed");
        sxml_sequence_release(value);
    }
    CALLGRIND_TOGGLE_COLLECT;
    sxml_xslt_result_document_collector_destroy(collector);
    sxml_xslt_stylesheet_destroy(sheet);
    printf("checksum %s\n", expected);
}

static sxml_sequence validate(bench *run, const sxml_schema *schema, sxml_item node) {
    sxml_validation_outcome outcome = {0};
    sxml_item validated;
    bench_check(run,
                sxml_schema_validate_node(
                    schema,
                    &(sxml_schema_validation_request){.node = node,
                                                      .validation_mode = SXML_VALIDATION_MODE_STRICT,
                                                      .error_record = &run->error,
                                                      .outcome = &outcome},
                    &validated),
                "Validation failed");
    const sxml_sequence value = sxml_sequence_from_item(validated);
    if (outcome.validity != SXML_VALIDITY_VALID) {
        bench_fail(run, "Assertion fixture failed validation");
    }
    return value;
}

static void measure_xsd(bench *run, sxml_sequence document, unsigned repeats) {
    const sxml_schema_document definition = {.document_source = SXML_SCHEMA_DOCUMENT_SOURCE_TEXT,
                                             .document_text = TEXT(schema_text)};
    sxml_schema *schema = NULL;
    bench_check(run,
                sxml_schema_create(
                    run->allocator,
                    &(sxml_schema_configuration){
                        .processor = run->processor,
                        .schema_documents = {.schema_documents = &definition,
                                             .schema_document_count = 1},
                        .error_record = &run->error},
                    &schema),
                "Could not compile assertion schema");
    sxml_item node;
    bench_check(run, sxml_sequence_get_item(document, (sxml_item_request){0}, &node),
                "Could not read the fixture");
    sxml_sequence_release(validate(run, schema, node));
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned i = 0; i < repeats; ++i) {
        sxml_sequence_release(validate(run, schema, node));
    }
    CALLGRIND_TOGGLE_COLLECT;
    sxml_schema_destroy(schema);
    puts("valid");
}

int main(int argc, char **argv) {
    const char *workload = argc > 1 ? argv[1] : "";
    const bool uses_graph = strcmp(workload, "graph") == 0 || graph_control(workload);
    const bool chain = argc == 3 && strcmp(argv[2], "chain") == 0;
    if ((argc != 2 && !(chain && uses_graph)) ||
        (!uses_graph && strcmp(workload, "xml") != 0 && strcmp(workload, "xslt") != 0 &&
         strcmp(workload, "xsd") != 0 && strcmp(workload, "xpath") != 0 && !xml_control(workload))) {
        bench_fail(NULL, "Usage: instruction_bench graph|xml|xpath|xslt|xsd|graph-fused-scan|graph-fused-xdm|"
                         "graph-dense-lookup|graph-dense-seen|graph-bulk-snapshots|"
                         "graph-packed|graph-pack-on-entry|"
                         "xml-fused-xdm|xml-fused-text [chain for graph workloads]");
    }
    bench run;
    bench_create(&run, (bench_configuration){0});
    const sxml_sequence document = input(&run, workload, chain);
    const unsigned repeats = 3;
    const uint64_t reachable = CHAIN_NODE_COUNT * 3 / 4;
    const uint64_t graph_checksum = chain ? reachable * (reachable + 1) * (2 * reachable + 1) / 6
                                          : UINT64_C(30144301);
    if (graph_control(workload)) {
        const sxml_sequence edges = make_adjacency(&run, document);
        measure_graph_control(&run, edges, workload, repeats, graph_checksum);
        sxml_sequence_release(edges);
    } else if (xml_control(workload)) {
        measure_xml_control(&run, document, strcmp(workload, "xml-fused-text") == 0, repeats);
    } else if (strcmp(workload, "xsd") == 0) {
        measure_xsd(&run, document, repeats);
    } else if (strcmp(workload, "xpath") == 0) {
        measure_xpath(&run, document, repeats);
    } else if (strcmp(workload, "xslt") == 0) {
        measure_xslt(&run, document, repeats);
    } else {
        measure_query(&run, document, repeats, uses_graph,
                      uses_graph ? graph_checksum : UINT64_C(2621382));
    }
    sxml_sequence_release(document);
    if (bench_destroy(&run) != 0) {
        bench_fail(NULL, "Processor leaked allocations");
    }
    return EXIT_SUCCESS;
}
