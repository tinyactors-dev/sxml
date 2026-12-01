#include "sxml_host.h"
#include "sxml/schema.h"
#include "sxml/xslt.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <valgrind/callgrind.h>

#define TEXT(value) ((sxml_byte_view)SXML_BYTE_VIEW_INITIALIZER(value))

enum { NODE_COUNT = 4095, CHAIN_NODE_COUNT = 511 };

void measure_graph_control(sxml_host_processor *host, sxml_host_value *edges,
                           const char *mode, unsigned repeats, uint64_t expected);
void measure_xml_control(sxml_host_processor *host, sxml_host_value *document,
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

static void fail(sxml_host_processor *processor, const char *description) {
    fprintf(stderr, "%s", description);
    if (processor != NULL) {
        const sxml_host_error *error = sxml_host_error_of(processor);
        if (error->description.byte_count != 0) {
            fprintf(stderr, ": %.*s", (int)error->description.byte_count,
                    error->description.bytes);
        }
    }
    fputc('\n', stderr);
    exit(EXIT_FAILURE);
}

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

static sxml_host_value *input(sxml_host_processor *processor, const char *workload, bool chain) {
    FILE *file = tmpfile();
    if (file == NULL) {
        fail(NULL, "Could not open fixture stream");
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
        fail(NULL, "Could not rewind fixture stream");
    }
    uint8_t *bytes = malloc((size_t)length);
    if (bytes == NULL || fread(bytes, 1, (size_t)length, file) != (size_t)length) {
        fail(NULL, "Could not read fixture stream");
    }
    fclose(file);
    sxml_host_value *document = sxml_host_parse(
        processor, &(sxml_host_parse_request){.input = {.bytes = bytes, .byte_count = (size_t)length}});
    free(bytes);
    if (document == NULL) {
        fail(processor, "Could not parse fixture");
    }
    return document;
}

static sxml_host_query *compile(sxml_host_processor *processor, sxml_byte_view source) {
    sxml_host_query *query = sxml_host_query_compile(
        processor, &(sxml_host_query_compile_request){.query_text = source});
    if (query == NULL) {
        fail(processor, "Could not compile query");
    }
    return query;
}

static void verify(sxml_host_processor *processor, sxml_host_query *query,
                   sxml_host_value *value, const char *expected) {
    if (value == NULL || sxml_host_query_serialize(query, value) != SXML_STATUS_OK) {
        fail(processor, "Could not check result");
    }
    const sxml_byte_view output = *sxml_host_output_of(processor);
    if (output.byte_count != strlen(expected) ||
        memcmp(output.bytes, expected, output.byte_count) != 0) {
        fprintf(stderr, "Expected %s, got %.*s\n", expected, (int)output.byte_count, output.bytes);
        exit(EXIT_FAILURE);
    }
}

static sxml_host_value *make_adjacency(sxml_host_processor *processor,
                                       sxml_host_value *document) {
    sxml_host_query *build = compile(processor, TEXT(adjacency));
    sxml_host_value *edges = sxml_host_query_evaluate(
        build, &(sxml_host_query_evaluate_request){.context_value = document});
    if (edges == NULL) {
        fail(processor, "Could not construct adjacency array");
    }
    sxml_host_query_destroy(build);
    return edges;
}

static void measure_query(sxml_host_processor *processor, sxml_host_value *document,
                          unsigned repeats, bool use_graph, uint64_t checksum) {
    sxml_host_query *query = compile(processor, use_graph ? TEXT(graph) : TEXT(audit));
    sxml_host_query_evaluate_request request = {.context_value = document};
    sxml_host_value *edges = NULL;
    sxml_host_binding binding = {.name.local_name = TEXT("graph")};
    if (use_graph) {
        edges = make_adjacency(processor, document);
        binding.value = edges;
        request = (sxml_host_query_evaluate_request){
            .variables = {.bindings = &binding, .binding_count = 1}};
    }
    char expected[32];
    snprintf(expected, sizeof expected, "%" PRIu64, checksum);
    sxml_host_value *value = sxml_host_query_evaluate(query, &request);
    verify(processor, query, value, expected);
    sxml_host_value_release(value);
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned i = 0; i < repeats; ++i) {
        value = sxml_host_query_evaluate(query, &request);
        if (value == NULL) {
            fail(processor, "Query failed");
        }
        sxml_host_value_release(value);
    }
    CALLGRIND_TOGGLE_COLLECT;
    sxml_host_value_release(edges);
    sxml_host_query_destroy(query);
    printf("checksum %s\n", expected);
}

static void measure_xpath(sxml_host_processor *processor, sxml_host_value *document,
                          unsigned repeats) {
    sxml_host_expression *query = sxml_host_compile(
        processor, &(sxml_host_compile_request){
            .expression_text = TEXT("sum(/inventory/entry/@units ! (. cast as xs:integer))")});
    if (query == NULL) {
        fail(processor, "Could not compile inventory query");
    }
    sxml_host_evaluate_request request = {.context_value = document};
    sxml_host_value *value = sxml_host_evaluate(query, &request);
    if (value == NULL || sxml_host_serialize(
            processor, &(sxml_host_serialize_request){.value = value}) != SXML_STATUS_OK) {
        fail(processor, "Could not evaluate inventory query");
    }
    char expected[32];
    const uint64_t total = (uint64_t)NODE_COUNT * (NODE_COUNT + 11) / 2;
    snprintf(expected, sizeof expected, "%" PRIu64, total);
    const sxml_byte_view output = *sxml_host_output_of(processor);
    if (output.byte_count != strlen(expected) || memcmp(output.bytes, expected, output.byte_count) != 0) {
        fail(processor, "Unexpected inventory total");
    }
    sxml_host_value_release(value);
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned i = 0; i < repeats; ++i) {
        value = sxml_host_evaluate(query, &request);
        if (value == NULL) {
            fail(processor, "Inventory query failed");
        }
        sxml_host_value_release(value);
    }
    CALLGRIND_TOGGLE_COLLECT;
    sxml_host_expression_destroy(query);
    printf("checksum %s\n", expected);
}

static void measure_xslt(sxml_host_processor *processor, sxml_host_value *document,
                         unsigned repeats) {
    sxml_host_stylesheet *sheet = sxml_host_stylesheet_compile(
        processor, &(sxml_host_stylesheet_compile_request){.stylesheet_text = TEXT(stylesheet)});
    if (sheet == NULL) {
        fail(processor, "Could not compile stylesheet");
    }
    sxml_host_transform_request request = {
        .global_context_item = document, .selects_unnamed_mode = 1,
        .invocation_kind = SXML_XSLT_INVOCATION_KIND_APPLY_TEMPLATES,
        .result_delivery = SXML_XSLT_RESULT_DELIVERY_RAW,
    };
    sxml_host_value *value = sxml_host_stylesheet_transform(sheet, &request);
    if (value == NULL) {
        fail(processor, "Could not transform fixture");
    }
    sxml_host_query *check = compile(processor, TEXT(
        "string-join((count(.//directory), count(.//file), sum(.//file/@bytes ! xs:integer(.)),"
        " count(.//file[@access = 'allow']), count(.//file[@access = 'deny'])), ',')"));
    sxml_host_value *checksum = sxml_host_query_evaluate(
        check, &(sxml_host_query_evaluate_request){.context_value = value});
    const char *expected = "2047,2048,4168704,81,116";
    verify(processor, check, checksum, expected);
    sxml_host_value_release(checksum);
    sxml_host_value_release(value);
    sxml_host_query_destroy(check);
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned i = 0; i < repeats; ++i) {
        value = sxml_host_stylesheet_transform(sheet, &request);
        if (value == NULL) {
            fail(processor, "Transform failed");
        }
        sxml_host_value_release(value);
    }
    CALLGRIND_TOGGLE_COLLECT;
    sxml_host_stylesheet_destroy(sheet);
    printf("checksum %s\n", expected);
}

static void measure_xsd(sxml_host_processor *processor, sxml_host_value *document,
                        unsigned repeats) {
    const sxml_host_schema_document definition = {.text = TEXT(schema_text)};
    sxml_host_schema *schema = sxml_host_schema_create(processor);
    if (schema == NULL || sxml_host_schema_compile(
            schema, &(sxml_host_schema_compile_request){
                        .documents = &definition, .document_count = 1}) != SXML_STATUS_OK) {
        fail(processor, "Could not compile assertion schema");
    }
    sxml_host_validate_request request = {.node = document, .validation_mode = SXML_VALIDATION_MODE_STRICT};
    sxml_host_value *value = sxml_host_schema_validate(schema, &request);
    if (value == NULL || request.validity != SXML_VALIDITY_VALID) {
        fail(processor, "Assertion fixture failed validation");
    }
    sxml_host_value_release(value);
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned i = 0; i < repeats; ++i) {
        value = sxml_host_schema_validate(schema, &request);
        if (value == NULL || request.validity != SXML_VALIDITY_VALID) {
            fail(processor, "Validation failed");
        }
        sxml_host_value_release(value);
    }
    CALLGRIND_TOGGLE_COLLECT;
    sxml_host_schema_destroy(schema);
    puts("valid");
}

int main(int argc, char **argv) {
    const char *workload = argc > 1 ? argv[1] : "";
    const bool uses_graph = strcmp(workload, "graph") == 0 || graph_control(workload);
    const bool chain = argc == 3 && strcmp(argv[2], "chain") == 0;
    if ((argc != 2 && !(chain && uses_graph)) ||
        (!uses_graph && strcmp(workload, "xml") != 0 && strcmp(workload, "xslt") != 0 &&
         strcmp(workload, "xsd") != 0 && strcmp(workload, "xpath") != 0 && !xml_control(workload))) {
        fail(NULL, "Usage: instruction_bench graph|xml|xpath|xslt|xsd|graph-fused-scan|graph-fused-xdm|"
                   "graph-dense-lookup|graph-dense-seen|graph-bulk-snapshots|"
                   "graph-packed|graph-pack-on-entry|"
                   "xml-fused-xdm|xml-fused-text [chain for graph workloads]");
    }
    sxml_host_processor_configuration config = {.feature_mask = UINT32_MAX};
    sxml_host_processor *processor = sxml_host_processor_create(&config);
    if (processor == NULL) {
        fail(NULL, "Could not create processor");
    }
    sxml_host_value *document = input(processor, workload, chain);
    const unsigned repeats = 3;
    const uint64_t reachable = CHAIN_NODE_COUNT * 3 / 4;
    const uint64_t graph_checksum = chain ? reachable * (reachable + 1) * (2 * reachable + 1) / 6
                                          : UINT64_C(30144301);
    if (graph_control(workload)) {
        sxml_host_value *edges = make_adjacency(processor, document);
        measure_graph_control(processor, edges, workload, repeats, graph_checksum);
        sxml_host_value_release(edges);
    } else if (xml_control(workload)) {
        measure_xml_control(processor, document, strcmp(workload, "xml-fused-text") == 0, repeats);
    } else if (strcmp(workload, "xsd") == 0) {
        measure_xsd(processor, document, repeats);
    } else if (strcmp(workload, "xpath") == 0) {
        measure_xpath(processor, document, repeats);
    } else if (strcmp(workload, "xslt") == 0) {
        measure_xslt(processor, document, repeats);
    } else {
        measure_query(processor, document, repeats, uses_graph,
                      uses_graph ? graph_checksum : UINT64_C(2621382));
    }
    sxml_host_value_release(document);
    if (sxml_host_processor_destroy(processor) != 0) {
        fail(NULL, "Processor leaked allocations");
    }
    return EXIT_SUCCESS;
}
