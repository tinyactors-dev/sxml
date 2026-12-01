#include "cast_internal.h"
#include "sxml_host_internal.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <valgrind/callgrind.h>

#define TEXT(value) ((sxml_byte_view)SXML_BYTE_VIEW_INITIALIZER(value))

typedef struct audit_control {
    sxml_item_heap *heap;
    sxml_name_identifier node;
    sxml_name_identifier policy;
    sxml_name_identifier bytes;
    bool use_attribute_text;
} audit_control;

static void require(bool passed, const char *description) {
    if (!passed) {
        fprintf(stderr, "XML control failed to %s\n", description);
        exit(EXIT_FAILURE);
    }
}

static sxml_node_description describe(sxml_node_reference node) {
    sxml_node_description description;
    require(sxml_node_describe(node, &description) == SXML_STATUS_OK, "describe a node");
    return description;
}

static sxml_name_identifier find_name(const sxml_name_pool *pool, sxml_byte_view name) {
    sxml_name_identifier found;
    require(sxml_name_pool_find_name(pool, &(sxml_name_request){.local_name = name}, &found),
            "resolve a fixture name");
    return found;
}

static sxml_node_reference attribute(sxml_node_reference node, uint32_t count,
                                      sxml_name_identifier name) {
    for (uint32_t i = 0; i < count; ++i) {
        ++node.node_index.index;
        if (describe(node).node_name.index == name.index) {
            return node;
        }
    }
    require(false, "find the named attribute");
    return node;
}

static uint64_t attribute_integer(const audit_control *run, sxml_node_reference node) {
    const sxml_type_identifier target = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER);
    sxml_sequence integer;
    if (run->use_attribute_text) {
        // The benchmark input has untyped attributes. The lexical cast
        // uses the runtime's existing parser and accepts its full syntax.
        sxml_byte_view text;
        require(sxml_node_get_content(node, &text) == SXML_STATUS_OK, "read attribute text");
        require(sxml_cast_make_value_from_text(run->heap, &(sxml_text_cast_request){
            .text = text, .target_type = target}, &integer) == SXML_STATUS_OK, "cast its text");
    } else {
        sxml_sequence atomized;
        require(sxml_node_make_typed_value(run->heap, &(sxml_node_value_request){.node = node},
                                          &atomized) == SXML_STATUS_OK, "atomize an attribute");
        require(sxml_cast_make_value(run->heap, &(sxml_cast_request){
            .value = atomized, .target_type = target}, &integer) == SXML_STATUS_OK,
            "cast the attribute value");
        sxml_sequence_release(atomized);
    }
    require(integer.content.representation == SXML_ITEM_REPRESENTATION_INTEGER &&
            integer.content.payload.integer >= 0, "read the fixture's inline integer");
    const uint64_t value = (uint64_t)integer.content.payload.integer;
    sxml_sequence_release(integer);
    return value;
}

static uint64_t audit(const audit_control *run, sxml_node_reference node,
                      sxml_node_description description, bool inherited) {
    const uint64_t policy = attribute_integer(
        run, attribute(node, description.attribute_count, run->policy));
    const bool allowed = policy == 0 ? inherited : policy == 2;
    uint64_t bytes = allowed ? attribute_integer(
        run, attribute(node, description.attribute_count, run->bytes)) : 0;
    if (description.has_children) {
        node.node_index = description.first_child;
        for (;;) {
            const sxml_node_description child = describe(node);
            if (child.node_kind == SXML_NODE_KIND_ELEMENT &&
                child.node_name.index == run->node.index) {
                bytes += audit(run, node, child, allowed);
            }
            if (!child.has_next_sibling) {
                break;
            }
            node.node_index = child.next_sibling;
        }
    }
    return bytes;
}

void measure_xml_control(sxml_host_processor *host, sxml_host_value *document,
                          bool use_attribute_text, unsigned repeats) {
    const sxml_name_pool *pool = sxml_processor_get_name_pool(host->processor);
    const audit_control run = {
        .heap = sxml_processor_get_item_heap(host->processor),
        .node = find_name(pool, TEXT("n")),
        .policy = find_name(pool, TEXT("policy")),
        .bytes = find_name(pool, TEXT("bytes")),
        .use_attribute_text = use_attribute_text,
    };
    sxml_node_reference root;
    require(sxml_item_get_node(document->sequence.content, &root) == SXML_STATUS_OK,
            "find the document node");
    const sxml_node_description document_node = describe(root);
    require(document_node.has_children, "find the root element");
    root.node_index = document_node.first_child;
    const sxml_node_description element = describe(root);
    require(element.node_kind == SXML_NODE_KIND_ELEMENT &&
            element.node_name.index == run.node.index, "read the fixture's root element");
    const uint64_t expected = UINT64_C(2621382);
    require(audit(&run, root, element, false) == expected, "match the audit checksum");
    uint64_t results[3];
    require(repeats == sizeof results / sizeof results[0], "fit the results buffer");
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned i = 0; i < repeats; ++i) {
        results[i] = audit(&run, root, element, false);
    }
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned i = 0; i < repeats; ++i) {
        require(results[i] == expected, "match the audit checksum");
    }
    printf("checksum %" PRIu64 "\n", expected);
}
