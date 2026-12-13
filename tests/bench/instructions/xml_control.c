#include "cast_internal.h"
#include "bench.h"
#include "sxml/name.h"
#include "sxml/tree.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <valgrind/callgrind.h>

/* A node still to audit: its reference and description, and whether its
   parent's policy allowed access. */
typedef struct audit_frame {
    sxml_node_reference node;
    sxml_node_description description;
    bool inherited;
} audit_frame;

typedef struct audit_control {
    sxml_item_heap *heap;
    sxml_name_identifier node;
    sxml_name_identifier policy;
    sxml_name_identifier bytes;
    bool use_attribute_text;
    /* The walk's explicit stack (D71): room for every node of the
       audited subtree, since each is pushed at most once. */
    audit_frame *frames;
    size_t frame_capacity;
} audit_control;

_Noreturn static void fail(const char *description) {
    (void)fprintf(stderr, "XML control failed to %s\n", description);
    exit(EXIT_FAILURE);
}

static sxml_node_description describe(sxml_node_reference node) {
    sxml_node_description description;
    if (sxml_node_describe(node, &description) != SXML_STATUS_OK) {
        fail("describe a node");
    }
    return description;
}

static sxml_name_identifier find_name(const sxml_name_pool *pool, sxml_byte_view name) {
    sxml_name_identifier found;
    if (!sxml_name_pool_find_name(pool, &(sxml_name_request){.local_name = name}, &found)) {
        fail("resolve a fixture name");
    }
    return found;
}

static sxml_node_reference attribute(sxml_node_reference node, uint32_t count,
                                      sxml_name_identifier name) {
    for (uint32_t attribute_index = 0; attribute_index < count; ++attribute_index) {
        ++node.node_index.index;
        if (describe(node).node_name.index == name.index) {
            return node;
        }
    }
    fail("find the named attribute");
}

static uint64_t attribute_integer(const audit_control *run, sxml_node_reference node) {
    const sxml_type_identifier target = sxml_builtin_type_identifier(SXML_TYPE_XS_INTEGER);
    sxml_sequence integer;
    if (run->use_attribute_text) {
        // The benchmark input has untyped attributes. The lexical cast
        // uses the runtime's existing parser and accepts its full syntax.
        sxml_byte_view text;
        if (sxml_node_get_content(node, &text) != SXML_STATUS_OK) {
            fail("read attribute text");
        }
        if (sxml_cast_make_value_from_text(
                run->heap, &(sxml_text_cast_request){.text = text, .target_type = target},
                &integer) != SXML_STATUS_OK) {
            fail("cast its text");
        }
    } else {
        sxml_sequence atomized;
        if (sxml_node_make_typed_value(run->heap, &(sxml_node_value_request){.node = node},
                                       &atomized) != SXML_STATUS_OK) {
            fail("atomize an attribute");
        }
        if (sxml_cast_make_value(run->heap,
                                 &(sxml_cast_request){.value = atomized, .target_type = target},
                                 &integer) != SXML_STATUS_OK) {
            fail("cast the attribute value");
        }
        sxml_sequence_release(atomized);
    }
    if (integer.content.representation != SXML_ITEM_REPRESENTATION_INTEGER ||
        integer.content.payload.integer < 0) {
        fail("read the fixture's inline integer");
    }
    const uint64_t value = (uint64_t)integer.content.payload.integer;
    sxml_sequence_release(integer);
    return value;
}

/* The bytes the policies allow in root's subtree: a node's policy 0
   inherits its parent's access, 2 allows and any other denies. */
static uint64_t audit(const audit_control *run, audit_frame root) {
    audit_frame *const frames = run->frames;
    frames[0] = root;
    size_t frame_count = 1;
    uint64_t bytes = 0;
    while (frame_count > 0) {
        frame_count -= 1;
        const audit_frame frame = frames[frame_count];
        const uint32_t attribute_count = frame.description.attribute_count;
        const uint64_t policy =
            attribute_integer(run, attribute(frame.node, attribute_count, run->policy));
        const bool allowed = policy == 0 ? frame.inherited : policy == 2;
        if (allowed) {
            bytes += attribute_integer(run, attribute(frame.node, attribute_count, run->bytes));
        }
        if (!frame.description.has_children) {
            continue;
        }
        sxml_node_reference node = frame.node;
        node.node_index = frame.description.first_child;
        for (;;) {
            const sxml_node_description child = describe(node);
            if (child.node_kind == SXML_NODE_KIND_ELEMENT &&
                child.node_name.index == run->node.index) {
                if (frame_count == run->frame_capacity) {
                    fail("fit the walk in its stack");
                }
                frames[frame_count] =
                    (audit_frame){.node = node, .description = child, .inherited = allowed};
                frame_count += 1;
            }
            if (!child.has_next_sibling) {
                break;
            }
            node.node_index = child.next_sibling;
        }
    }
    return bytes;
}

void sxml_bench_measure_xml_control(bench *host, const bench_xml_workload *workload) {
    const unsigned repeats = workload->repeats;
    const sxml_name_pool *pool = host->names;
    sxml_node_reference root;
    if (sxml_item_get_node(workload->document.content, &root) != SXML_STATUS_OK) {
        fail("find the document node");
    }
    const sxml_node_description document_node = describe(root);
    if (!document_node.has_children) {
        fail("find the root element");
    }
    root.node_index = document_node.first_child;
    const sxml_node_description element = describe(root);
    const size_t frame_capacity = (size_t)element.last_descendant.index - root.node_index.index + 1;
    const audit_control run = {
        .heap = host->heap,
        .node = find_name(pool, TEXT("n")),
        .policy = find_name(pool, TEXT("policy")),
        .bytes = find_name(pool, TEXT("bytes")),
        .use_attribute_text = workload->uses_attribute_text,
        .frames =
            sxml_bench_allocate(sxml_default_allocator(), frame_capacity * sizeof(audit_frame)),
        .frame_capacity = frame_capacity,
    };
    if (element.node_kind != SXML_NODE_KIND_ELEMENT || element.node_name.index != run.node.index) {
        fail("read the fixture's root element");
    }
    const audit_frame start = {.node = root, .description = element, .inherited = false};
    const uint64_t expected = UINT64_C(2621382);
    if (audit(&run, start) != expected) {
        fail("match the audit checksum");
    }
    uint64_t results[3];
    if (repeats != sizeof results / sizeof results[0]) {
        fail("fit the results buffer");
    }
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned repeat = 0; repeat < repeats; ++repeat) {
        results[repeat] = audit(&run, start);
    }
    CALLGRIND_TOGGLE_COLLECT;
    for (unsigned repeat = 0; repeat < repeats; ++repeat) {
        if (results[repeat] != expected) {
            fail("match the audit checksum");
        }
    }
    sxml_allocator_release(sxml_default_allocator(), run.frames);
    (void)printf("checksum %" PRIu64 "\n", expected);
}
