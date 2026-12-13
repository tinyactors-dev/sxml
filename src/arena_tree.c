/*
 * The arena tree: the built-in tree and its tree builder
 * (include/sxml/tree.h; docs/DECISIONS.md D40 and D67).
 *
 * Golden file: src/memory.c (lifecycle, composite memory requirements,
 * checked sizes, comments).
 *
 * Specification: XDM 4.0, section 6 and 7.5 (node kinds and their
 * properties), section 7.5.7.1 (adjacent text merges, empty text makes no
 * node, except a parentless one, D163); XSLT 4.0, section 5.7.3 "Namespace Fixup"; XQuery 4.0, "Element
 * Constructors" (XQDY0025, XQDY0102, XQDY0101, XQDY0044).
 *
 * Layout
 * ------
 * All memory comes from one sxml_arena over initial_memory and the
 * configured allocator (D24), released together at finalize. A growable
 * tree without initial memory gets a small region with its own allocation
 * as the arena's first memory, so a tree of a few nodes needs no block
 * (sized arenas, D163).
 * - Nodes live in node segments: segment k holds 2 * 2^k nodes, allocated
 *   when the first of them is added, so nodes never move and no array is
 *   copied as the tree grows. Locations, when kept, use a second set of
 *   segments with the same layout.
 * - Node content (text, attribute values, comments, processing-instruction
 *   data) and copied URIs go to the text store: blocks filled back to
 *   back. Adjacent text events append to the store's pending bytes, which
 *   become one text node at the next other event; a pending run that
 *   outgrows its block moves to a larger one, the only copy.
 * - In-scope namespace lists are arrays in the arena. An element that
 *   declares nothing new shares its parent's list (D40).
 *
 * Building
 * --------
 * The open node is the innermost started document or element; parents are
 * found through the nodes, so no stack is kept. An element's header (its
 * namespace bindings and attributes) stays open until its first content
 * or its end; then namespace fixup runs and its in-scope namespace list is
 * made. Attributes are nodes right after their element (D39), added as
 * they come; duplicate names are found by a scan, or by a hash index once
 * an element has more than a few attributes, so many attributes stay
 * linear.
 */
#include "hash_internal.h"
#include "memory_internal.h"
#include "sort_internal.h"
#include "tree_internal.h"
#include "xml_internal.h"

#include "sxml/string.h"
#include "sxml/xdm.h"
#include "xdm_internal.h"

#include <stdalign.h>
#include <string.h>

/* ------------------------------------------------------------ Constants */

/* Nodes in segment 0; segment k holds this times 2^k. A power of two. */
#define SXML_ARENA_TREE_FIRST_SEGMENT_NODE_COUNT 2U
/* log2 of SXML_ARENA_TREE_FIRST_SEGMENT_NODE_COUNT. */
#define SXML_ARENA_TREE_FIRST_SEGMENT_SHIFT 1U
/* Enough segments for every node index below UINT32_MAX. */
#define SXML_ARENA_TREE_SEGMENT_COUNT 32U
/* Keep the first four segment pointers inline for fragments up to 30
   nodes. Larger trees allocate the rest of the directory on demand. */
#define SXML_ARENA_TREE_INLINE_SEGMENT_COUNT 4U
/* The arena's block size when it can grow. Small: evaluation builds
   many one-element trees (each XQuery element constructor makes one), and
   the node segments, which double, outgrow it and get blocks of their
   own. */
#define SXML_ARENA_TREE_BLOCK_BYTE_COUNT 4096U
/* Memory placed right after a growable arena tree that has no initial
   memory of its own, used before the first block: a tree of a few nodes,
   the most common constructed tree, then takes one allocation of about
   one and a half kilobytes instead of a four-kilobyte block more (sized
   arenas, D163). */
#define SXML_ARENA_TREE_INLINE_BYTE_COUNT 768U
/* Text store blocks start at the minimum and double up to the maximum,
   unless one pending run needs more: then twice what it holds. */
#define SXML_ARENA_TREE_MINIMUM_TEXT_BLOCK_BYTE_COUNT 64U
#define SXML_ARENA_TREE_MAXIMUM_TEXT_BLOCK_BYTE_COUNT 1048576U
/* Above this many attributes an element's duplicate check uses a hash
   index instead of a scan. */
#define SXML_ARENA_TREE_ATTRIBUTE_SCAN_LIMIT 8U
#define SXML_ARENA_TREE_MINIMUM_ATTRIBUTE_SLOT_COUNT 32U
/* Initial capacity of the declared namespace binding list. */
#define SXML_ARENA_TREE_MINIMUM_DECLARED_CAPACITY 8U

/* Node flags. */
#define SXML_ARENA_NODE_HAS_PARENT 0x01U
#define SXML_ARENA_NODE_HAS_PREVIOUS_SIBLING 0x02U
#define SXML_ARENA_NODE_HAS_NEXT_SIBLING 0x04U
#define SXML_ARENA_NODE_HAS_CHILD 0x08U
#define SXML_ARENA_NODE_IS_ID 0x10U
#define SXML_ARENA_NODE_IS_IDREFS 0x20U
#define SXML_ARENA_NODE_IS_NILLED 0x40U
/* A text node to serialize as CDATA sections (glossary cdata_section). */
#define SXML_ARENA_NODE_IS_CDATA_SECTION 0x80U
/* A text node whose escaping is disabled (glossary
   disable_output_escaping, D188). */
#define SXML_ARENA_NODE_DISABLES_OUTPUT_ESCAPING 0x100U

/* --------------------------------------------------------------- Types */

/* One stored node. */
typedef struct sxml_arena_node {
    /* By node_kind (one or the other, so a node is 16 bytes smaller). */
    union {
        /* Text, comment, processing-instruction data, attribute value,
           namespace URI. */
        sxml_byte_view content;
        /* Elements: the in-scope namespaces, possibly the parent's
           array. */
        sxml_namespace_binding_view namespace_bindings;
    };
    sxml_name_identifier node_name;
    sxml_namespace_prefix_identifier namespace_prefix;
    sxml_type_identifier type_annotation;
    uint32_t parent;
    uint32_t last_descendant;
    uint32_t attribute_count;
    uint32_t last_child;
    uint32_t previous_sibling;
    uint32_t next_sibling;
    uint8_t node_kind;
    uint16_t flags;
} sxml_arena_node;

/* An unparsed entity, in a list newest first. */
typedef struct sxml_arena_unparsed_entity {
    sxml_unparsed_entity entity;
    struct sxml_arena_unparsed_entity *next_entity;
} sxml_arena_unparsed_entity;

/* The entity base URI of an element (glossary `entity_base_uri`), in a
   list newest first: few elements have one. */
typedef struct sxml_arena_entity_base_uri {
    uint32_t node_number;
    sxml_byte_view base_uri;
    struct sxml_arena_entity_base_uri *next_base_uri;
} sxml_arena_entity_base_uri;

/* XML 1.0 section 2.7 delimiters are lexical information. The run is
   keyed by the next preorder number and the open parent. Nonempty text
   will take that number. If all sections were empty, the key marks a gap
   before the next child or at the end of the parent's content. */
typedef struct sxml_arena_cdata_run {
    uint32_t node_number;
    uint32_t parent;
    size_t first_section;
    size_t count;
} sxml_arena_cdata_run;

typedef struct sxml_arena_cdata {
    sxml_cdata_section *sections;
    size_t section_count;
    size_t section_capacity;
    sxml_arena_cdata_run *runs;
    size_t run_count;
    size_t run_capacity;
} sxml_arena_cdata;

/* Where building is. */
typedef enum sxml_arena_tree_phase {
    /* No event yet. */
    SXML_ARENA_TREE_PHASE_EMPTY,
    /* A document or element root is open. */
    SXML_ARENA_TREE_PHASE_BUILDING,
    /* The root is parentless text, still taking adjacent text events. */
    SXML_ARENA_TREE_PHASE_TOP_TEXT,
    /* The root is complete; only sxml_arena_tree_finish may follow. */
    SXML_ARENA_TREE_PHASE_COMPLETE,
    /* The tree has been handed out. */
    SXML_ARENA_TREE_PHASE_FINISHED,
} sxml_arena_tree_phase;

struct sxml_arena_tree {
    sxml_arena_tree_configuration configuration;
    sxml_allocator owning_allocator;
    sxml_arena *arena;
    sxml_name_pool *name_pool;
    sxml_arena_tree_phase phase;
    /* The tree wrapper, placed here by sxml_arena_tree_finish. */
    struct sxml_tree tree_storage;
    sxml_tree *tree;

    /* Nodes and their locations. */
    sxml_arena_node *node_segments[SXML_ARENA_TREE_INLINE_SEGMENT_COUNT];
    sxml_arena_node **extended_node_segments;
    /* SXML_ARENA_TREE_SEGMENT_COUNT pointers, made at the first node when
       keeps_locations; NULL otherwise. */
    sxml_source_location **location_segments;
    uint32_t node_count;

    /* The innermost open document or element, and how many elements are
       open (for maximum_depth). */
    bool has_open_node;
    uint32_t open_node;
    uint32_t element_depth;

    /* The element whose header is open, its declared namespace bindings,
       and the hash index of its attributes once it has many. */
    bool is_in_header;
    uint32_t header_element;
    /* The header element inherits nothing from its parent (copy-namespaces
       no-inherit, D69). */
    bool header_ignores_parent_namespaces;
    sxml_namespace_binding *declared_bindings;
    size_t declared_binding_count;
    size_t declared_binding_capacity;
    uint32_t *attribute_slots;
    size_t attribute_slot_capacity;
    size_t active_attribute_slot_count;
    bool has_attribute_index;
    /* The pending text's events ask for CDATA sections (D163, D274). */
    bool pending_text_is_cdata_section;
    /* The pending text's events disable output escaping (D188). */
    bool pending_text_disables_output_escaping;

    /* The text store. */
    uint8_t *text_block;
    size_t text_block_byte_count;
    size_t text_used_byte_count;
    size_t pending_text_offset;
    size_t text_byte_total;
    sxml_arena_cdata *cdata;
    sxml_source_location pending_text_location;
    sxml_byte_view last_source_name;

    /* The base namespace list, holding only the xml binding (XML
       Namespaces 1.0, section 3: xml is bound in every element). */
    sxml_namespace_binding_view base_bindings;
    bool has_extended_namespace_bindings;
    uint32_t generated_prefix_count;

    sxml_byte_view document_uri;
    sxml_byte_view base_uri;
    sxml_arena_unparsed_entity *newest_entity;
    size_t entity_count;
    sxml_arena_entity_base_uri *newest_base_uri;
};

/* -------------------------------------------------------------- Errors */

static const sxml_static_error sxml_arena_tree_duplicate_attribute_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XQDY0025"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "an element has two attributes with the same name"),
};

static const sxml_static_error sxml_arena_tree_conflicting_binding_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XQDY0102"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "an element binds one prefix to two namespace URIs"),
};

static const sxml_static_error sxml_arena_tree_reserved_binding_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XQDY0101"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "a namespace binding misuses the xml or xmlns prefix or namespace"),
};

static const sxml_static_error sxml_arena_tree_xmlns_attribute_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XQDY0044"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "an attribute name is in the xmlns namespace"),
};

static sxml_status sxml_arena_tree_report(
    const sxml_arena_tree *arena_tree, const sxml_static_error *error) {
    return sxml_error_record_report(arena_tree->configuration.error_record,
                                    error);
}

/* ------------------------------------------------------------ Lifecycle */

static bool sxml_arena_tree_configuration_is_valid(
    const sxml_arena_tree_configuration *configuration) {
    bool initial_memory_is_valid = configuration->initial_memory.bytes != NULL ||
                                   configuration->initial_memory.byte_count == 0;
    bool policy_is_valid =
        configuration->duplicate_attribute_policy ==
            SXML_DUPLICATE_ATTRIBUTE_POLICY_REJECT ||
        configuration->duplicate_attribute_policy ==
            SXML_DUPLICATE_ATTRIBUTE_POLICY_REPLACE;
    return configuration->item_heap != NULL && initial_memory_is_valid &&
           policy_is_valid;
}

static sxml_arena_configuration sxml_arena_tree_arena_configuration(
    const sxml_arena_tree_configuration *configuration) {
    bool can_grow = !sxml_allocator_is_null(configuration->allocator);
    return (sxml_arena_configuration){
        .block_allocator = configuration->allocator,
        .block_byte_count = can_grow ? SXML_ARENA_TREE_BLOCK_BYTE_COUNT : 0,
        .maximum_block_byte_count = 0,
        .initial_memory = configuration->initial_memory,
    };
}

/* The layout of an arena tree's memory: the struct, then its arena. */
typedef struct sxml_arena_tree_layout {
    sxml_memory_requirements requirements;
    size_t arena_offset;
    /* SXML_ARENA_TREE_INLINE_BYTE_COUNT bytes for the arena's initial
       memory, when the tree can grow and has none of its own; else 0. */
    size_t inline_offset;
    size_t inline_byte_count;
} sxml_arena_tree_layout;

/* Whether the tree takes SXML_ARENA_TREE_INLINE_BYTE_COUNT bytes of
   initial memory with itself. */
static bool sxml_arena_tree_has_inline_memory(
    const sxml_arena_tree_configuration *configuration) {
    return !sxml_allocator_is_null(configuration->allocator) &&
           configuration->initial_memory.byte_count == 0;
}

static sxml_status sxml_arena_tree_compute_layout(
    const sxml_arena_tree_configuration *configuration,
    sxml_arena_tree_layout *layout) {
    if (!sxml_arena_tree_configuration_is_valid(configuration)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_arena_configuration arena_configuration =
        sxml_arena_tree_arena_configuration(configuration);
    sxml_memory_requirements arena_requirements = {.byte_count = 0,
                                                   .alignment = 1};
    sxml_status status = sxml_arena_memory_requirements(&arena_configuration,
                                                        &arena_requirements);
    if (status != SXML_STATUS_OK) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_memory_requirements requirements = {.byte_count = 0, .alignment = 1};
    size_t tree_offset = 0;
    size_t arena_offset = 0;
    status = sxml_memory_requirements_append(
        &requirements,
        (sxml_memory_requirements){.byte_count = sizeof(struct sxml_arena_tree),
                                   .alignment = alignof(struct sxml_arena_tree)},
        &tree_offset);
    if (status == SXML_STATUS_OK) {
        status = sxml_memory_requirements_append(
            &requirements, arena_requirements, &arena_offset);
    }
    size_t inline_offset = 0;
    const size_t inline_byte_count = sxml_arena_tree_has_inline_memory(configuration)
                                         ? SXML_ARENA_TREE_INLINE_BYTE_COUNT
                                         : 0;
    if (status == SXML_STATUS_OK && inline_byte_count > 0) {
        status = sxml_memory_requirements_append(
            &requirements,
            (sxml_memory_requirements){.byte_count = inline_byte_count,
                                       .alignment = alignof(max_align_t)},
            &inline_offset);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *layout = (sxml_arena_tree_layout){.requirements = requirements,
                                       .arena_offset = arena_offset,
                                       .inline_offset = inline_offset,
                                       .inline_byte_count = inline_byte_count};
    return SXML_STATUS_OK;
}

sxml_status sxml_arena_tree_memory_requirements(
    const sxml_arena_tree_configuration *configuration,
    sxml_memory_requirements *requirements) {
    sxml_arena_tree_layout layout = {.requirements = {.byte_count = 0, .alignment = 1},
                                     .arena_offset = 0,
                                     .inline_offset = 0,
                                     .inline_byte_count = 0};
    sxml_status status = sxml_arena_tree_compute_layout(configuration, &layout);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *requirements = layout.requirements;
    return SXML_STATUS_OK;
}

/* Places the arena tree; initialize and create share it. */
static sxml_status sxml_arena_tree_place(
    sxml_memory_view memory,
    const sxml_arena_tree_configuration *configuration,
    sxml_arena_tree **arena_tree) {
    sxml_arena_tree_layout layout = {.requirements = {.byte_count = 0, .alignment = 1},
                                     .arena_offset = 0,
                                     .inline_offset = 0,
                                     .inline_byte_count = 0};
    sxml_status status = sxml_arena_tree_compute_layout(configuration, &layout);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    status = sxml_memory_view_check_requirements(memory, layout.requirements);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_memory_view arena_memory = {.bytes = NULL, .byte_count = 0};
    status = sxml_memory_view_slice(
        memory,
        (sxml_byte_range){.byte_offset = layout.arena_offset,
                          .byte_count = (layout.inline_byte_count > 0 ? layout.inline_offset
                                                                     : memory.byte_count) -
                                        layout.arena_offset},
        &arena_memory);
    sxml_memory_view inline_memory = {.bytes = NULL, .byte_count = 0};
    if (status == SXML_STATUS_OK && layout.inline_byte_count > 0) {
        status = sxml_memory_view_slice(
            memory,
            (sxml_byte_range){.byte_offset = layout.inline_offset,
                              .byte_count = layout.inline_byte_count},
            &inline_memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_arena_configuration arena_configuration =
        sxml_arena_tree_arena_configuration(configuration);
    if (layout.inline_byte_count > 0) {
        arena_configuration.initial_memory = inline_memory;
    }
    sxml_arena *arena = NULL;
    status = sxml_arena_initialize(arena_memory, &arena_configuration, &arena);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    void *placement = memory.bytes;
    sxml_arena_tree *new_arena_tree = placement;
    memset(new_arena_tree, 0, sizeof(*new_arena_tree));
    new_arena_tree->configuration = *configuration;
    new_arena_tree->arena = arena;
    new_arena_tree->name_pool =
        sxml_item_heap_get_name_pool(configuration->item_heap);
    new_arena_tree->phase = SXML_ARENA_TREE_PHASE_EMPTY;
    new_arena_tree->tree = NULL;
    *arena_tree = new_arena_tree;
    return SXML_STATUS_OK;
}

sxml_status sxml_arena_tree_initialize(
    sxml_memory_view memory,
    const sxml_arena_tree_configuration *configuration,
    sxml_arena_tree **arena_tree) {
    /* A tree in caller memory cannot free that memory itself. */
    if (configuration->is_destroyed_when_unreferenced) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return sxml_arena_tree_place(memory, configuration, arena_tree);
}

void sxml_arena_tree_finalize(sxml_arena_tree *arena_tree) {
    if (arena_tree == NULL) {
        return;
    }
    sxml_tree_finalize(arena_tree->tree);
    arena_tree->tree = NULL;
    sxml_arena_finalize(arena_tree->arena);
}

sxml_status sxml_arena_tree_create(
    sxml_allocator allocator,
    const sxml_arena_tree_configuration *configuration,
    sxml_arena_tree **arena_tree) {
    sxml_memory_requirements requirements = {.byte_count = 0, .alignment = 1};
    sxml_status status =
        sxml_arena_tree_memory_requirements(configuration, &requirements);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    void *memory = NULL;
    status = sxml_allocator_allocate(allocator,
                                     (sxml_allocation_request){
                                         .byte_count = requirements.byte_count,
                                         .alignment = requirements.alignment,
                                     },
                                     &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_arena_tree *new_arena_tree = NULL;
    status = sxml_arena_tree_place(
        (sxml_memory_view){.bytes = memory,
                           .byte_count = requirements.byte_count},
        configuration, &new_arena_tree);
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(allocator, memory);
        return status;
    }
    new_arena_tree->owning_allocator = allocator;
    *arena_tree = new_arena_tree;
    return SXML_STATUS_OK;
}

void sxml_arena_tree_destroy(sxml_arena_tree *arena_tree) {
    if (arena_tree == NULL) {
        return;
    }
    /* Finalizing may not touch the tree afterwards, so keep the allocator. */
    sxml_allocator owning_allocator = arena_tree->owning_allocator;
    sxml_arena_tree_finalize(arena_tree);
    sxml_allocator_release(owning_allocator, arena_tree);
}

/* ---------------------------------------------------------- Segments */

/* Which segment holds a node, and where in it. */
typedef struct sxml_segment_position {
    size_t segment_index;
    size_t offset;
} sxml_segment_position;

static unsigned sxml_arena_tree_highest_bit(uint64_t value) {
#if defined(__GNUC__) || defined(__clang__)
    return 63U - (unsigned)__builtin_clzll(value);
#else
    unsigned bit = 0;
    while (value > 1) {
        value >>= 1;
        bit += 1;
    }
    return bit;
#endif
}

/*
 * Segment k covers node numbers 2 * (2^k - 1) to 2 * (2^(k+1) - 1) - 1,
 * so node_number + 2 has its highest bit at k + 1 and the bits below it
 * are the offset.
 */
static sxml_segment_position sxml_arena_tree_locate(uint32_t node_number) {
    uint64_t shifted =
        (uint64_t)node_number + SXML_ARENA_TREE_FIRST_SEGMENT_NODE_COUNT;
    unsigned highest_bit = sxml_arena_tree_highest_bit(shifted);
    return (sxml_segment_position){
        .segment_index = highest_bit - SXML_ARENA_TREE_FIRST_SEGMENT_SHIFT,
        .offset = (size_t)(shifted - ((uint64_t)1 << highest_bit)),
    };
}

static size_t sxml_arena_tree_segment_node_count(size_t segment_index) {
    return (size_t)SXML_ARENA_TREE_FIRST_SEGMENT_NODE_COUNT << segment_index;
}

static sxml_arena_node *const *sxml_arena_tree_node_segment(
    const sxml_arena_tree *arena_tree, size_t segment_index) {
    if (segment_index < SXML_ARENA_TREE_INLINE_SEGMENT_COUNT) {
        return &arena_tree->node_segments[segment_index];
    }
    return &arena_tree->extended_node_segments[segment_index - SXML_ARENA_TREE_INLINE_SEGMENT_COUNT];
}

static sxml_arena_node *sxml_arena_tree_get_node(
    const sxml_arena_tree *arena_tree, uint32_t node_number) {
    sxml_segment_position position = sxml_arena_tree_locate(node_number);
    return &(*sxml_arena_tree_node_segment(arena_tree, position.segment_index))[position.offset];
}

static sxml_source_location *sxml_arena_tree_get_location(
    const sxml_arena_tree *arena_tree, uint32_t node_number) {
    sxml_segment_position position = sxml_arena_tree_locate(node_number);
    return &arena_tree
                ->location_segments[position.segment_index][position.offset];
}

static sxml_status sxml_arena_tree_allocate(sxml_arena_tree *arena_tree,
                                            sxml_allocation_request request,
                                            void **memory) {
    return sxml_arena_allocate(arena_tree->arena, request, memory);
}

/* An array of element_count elements of one size and alignment. */
typedef struct sxml_array_request {
    size_t element_count;
    size_t element_byte_count;
    size_t alignment;
} sxml_array_request;

static sxml_status sxml_arena_tree_allocate_array(sxml_arena_tree *arena_tree,
                                                  sxml_array_request request,
                                                  void **memory) {
    size_t byte_count = 0;
    sxml_status status = sxml_size_multiply(
        request.element_count, request.element_byte_count, &byte_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_arena_tree_allocate(
        arena_tree,
        (sxml_allocation_request){.byte_count = byte_count,
                                  .alignment = request.alignment},
        memory);
}

/* Makes sure the segments for node_count holding one more node exist. */
static sxml_status sxml_arena_tree_reserve_node(sxml_arena_tree *arena_tree) {
    sxml_segment_position position =
        sxml_arena_tree_locate(arena_tree->node_count);
    size_t segment_index = position.segment_index;
    size_t node_count = sxml_arena_tree_segment_node_count(segment_index);
    sxml_arena_node **segment;
    if (segment_index < SXML_ARENA_TREE_INLINE_SEGMENT_COUNT) {
        segment = &arena_tree->node_segments[segment_index];
    } else {
        if (arena_tree->extended_node_segments == NULL) {
            const size_t byte_count = (SXML_ARENA_TREE_SEGMENT_COUNT - SXML_ARENA_TREE_INLINE_SEGMENT_COUNT) *
                                      sizeof(sxml_arena_node *);
            void *memory = NULL;
            const sxml_status status = sxml_arena_tree_allocate(arena_tree,
                (sxml_allocation_request){.byte_count = byte_count, .alignment = alignof(sxml_arena_node *)},
                &memory);
            if (status != SXML_STATUS_OK) {
                return status;
            }
            memset(memory, 0, byte_count);
            arena_tree->extended_node_segments = (sxml_arena_node **)memory;
        }
        segment = &arena_tree->extended_node_segments[segment_index - SXML_ARENA_TREE_INLINE_SEGMENT_COUNT];
    }
    if (*segment == NULL) {
        void *memory = NULL;
        sxml_status status = sxml_arena_tree_allocate_array(
            arena_tree,
            (sxml_array_request){.element_count = node_count,
                                 .element_byte_count = sizeof(sxml_arena_node),
                                 .alignment = alignof(sxml_arena_node)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        *segment = memory;
    }
    if (arena_tree->configuration.keeps_locations && arena_tree->location_segments == NULL) {
        void *memory = NULL;
        sxml_status status = sxml_arena_tree_allocate_array(
            arena_tree,
            (sxml_array_request){.element_count = SXML_ARENA_TREE_SEGMENT_COUNT,
                                 .element_byte_count = sizeof(sxml_source_location *),
                                 .alignment = alignof(sxml_source_location *)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        memset(memory, 0, SXML_ARENA_TREE_SEGMENT_COUNT * sizeof(sxml_source_location *));
        arena_tree->location_segments = (sxml_source_location **)memory;
    }
    if (arena_tree->configuration.keeps_locations &&
        arena_tree->location_segments[segment_index] == NULL) {
        void *memory = NULL;
        sxml_status status = sxml_arena_tree_allocate_array(
            arena_tree,
            (sxml_array_request){
                .element_count = node_count,
                .element_byte_count = sizeof(sxml_source_location),
                .alignment = alignof(sxml_source_location)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        arena_tree->location_segments[segment_index] = memory;
    }
    return SXML_STATUS_OK;
}

/* --------------------------------------------------------- Text store */

static bool sxml_arena_tree_has_pending_text(
    const sxml_arena_tree *arena_tree) {
    return arena_tree->text_used_byte_count > arena_tree->pending_text_offset;
}

/* Moves the pending bytes to a block with room for more_byte_count more. */
static sxml_status sxml_arena_tree_grow_text_store(sxml_arena_tree *arena_tree,
                                                   size_t more_byte_count) {
    size_t pending_byte_count =
        arena_tree->text_used_byte_count - arena_tree->pending_text_offset;
    size_t needed_byte_count = 0;
    sxml_status status =
        sxml_size_add(pending_byte_count, more_byte_count, &needed_byte_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    size_t block_byte_count = arena_tree->text_block_byte_count * 2;
    if (block_byte_count < SXML_ARENA_TREE_MINIMUM_TEXT_BLOCK_BYTE_COUNT) {
        block_byte_count = SXML_ARENA_TREE_MINIMUM_TEXT_BLOCK_BYTE_COUNT;
    }
    if (block_byte_count > SXML_ARENA_TREE_MAXIMUM_TEXT_BLOCK_BYTE_COUNT) {
        block_byte_count = SXML_ARENA_TREE_MAXIMUM_TEXT_BLOCK_BYTE_COUNT;
    }
    if (block_byte_count < needed_byte_count) {
        /* A run longer than the largest block gets room for as much again
           as it holds: it is copied once per doubling, so a run of n
           bytes costs O(n) copying and at most about 4n bytes of blocks
           (the arena keeps the ones it left). Room for only what it
           needs copied the run at each event: quadratic time and memory
           (D295). */
        block_byte_count = needed_byte_count;
        size_t grown_byte_count = 0;
        if (sxml_size_add(needed_byte_count, pending_byte_count, &grown_byte_count) ==
            SXML_STATUS_OK) {
            block_byte_count = grown_byte_count;
        }
    }
    void *memory = NULL;
    status = sxml_arena_tree_allocate(
        arena_tree,
        (sxml_allocation_request){.byte_count = block_byte_count,
                                  .alignment = 1},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint8_t *block = memory;
    if (pending_byte_count != 0) {
        memcpy(block, arena_tree->text_block + arena_tree->pending_text_offset,
               pending_byte_count);
    }
    arena_tree->text_block = block;
    arena_tree->text_block_byte_count = block_byte_count;
    arena_tree->text_used_byte_count = pending_byte_count;
    arena_tree->pending_text_offset = 0;
    return SXML_STATUS_OK;
}

/* Appends bytes to the pending bytes of the text store. */
static sxml_status sxml_arena_tree_append_text(sxml_arena_tree *arena_tree,
                                               sxml_byte_view bytes) {
    if (bytes.byte_count == 0) {
        return SXML_STATUS_OK;
    }
    size_t maximum = arena_tree->configuration.maximum_text_byte_count;
    if (maximum != 0 && bytes.byte_count > maximum - arena_tree->text_byte_total) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    if (bytes.byte_count > arena_tree->text_block_byte_count -
                               arena_tree->text_used_byte_count) {
        sxml_status status =
            sxml_arena_tree_grow_text_store(arena_tree, bytes.byte_count);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    memcpy(arena_tree->text_block + arena_tree->text_used_byte_count,
           bytes.bytes, bytes.byte_count);
    arena_tree->text_used_byte_count += bytes.byte_count;
    arena_tree->text_byte_total += bytes.byte_count;
    return SXML_STATUS_OK;
}

/* Ends the pending bytes and returns them; the store owns them. */
static sxml_byte_view sxml_arena_tree_take_text(sxml_arena_tree *arena_tree) {
    size_t byte_count =
        arena_tree->text_used_byte_count - arena_tree->pending_text_offset;
    sxml_byte_view text = {
        .bytes = byte_count == 0
                     ? NULL
                     : arena_tree->text_block + arena_tree->pending_text_offset,
        .byte_count = byte_count,
    };
    arena_tree->pending_text_offset = arena_tree->text_used_byte_count;
    return text;
}

/* Copies bytes into the text store; must not run while text is pending. */
static sxml_status sxml_arena_tree_copy_text(sxml_arena_tree *arena_tree,
                                             sxml_byte_view bytes,
                                             sxml_byte_view *copy) {
    sxml_status status = sxml_arena_tree_append_text(arena_tree, bytes);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *copy = sxml_arena_tree_take_text(arena_tree);
    return SXML_STATUS_OK;
}

/*
 * A location with its source name copied, or the empty location when
 * locations are not kept. Consecutive nodes usually share a source name,
 * so the last copy is reused when the text is equal.
 */
static sxml_status sxml_arena_tree_copy_location(
    sxml_arena_tree *arena_tree, const sxml_source_location *location,
    sxml_source_location *copy) {
    sxml_source_location new_location = {
        .source_name = {.bytes = NULL, .byte_count = 0},
        .line_number = 0,
        .column_number = 0,
        .byte_offset = 0};
    if (arena_tree->configuration.keeps_locations) {
        new_location = *location;
        if (!sxml_byte_view_equals(location->source_name,
                                   arena_tree->last_source_name)) {
            sxml_status status = sxml_arena_tree_copy_text(
                arena_tree, location->source_name,
                &arena_tree->last_source_name);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        new_location.source_name = arena_tree->last_source_name;
    }
    *copy = new_location;
    return SXML_STATUS_OK;
}

/* ---------------------------------------------------------------- Nodes */

/* A node to add: its kind, name and where it was. */
typedef struct sxml_new_node {
    sxml_node_kind node_kind;
    sxml_name_identifier node_name;
    sxml_namespace_prefix_identifier namespace_prefix;
    sxml_type_identifier type_annotation;
    uint16_t flags;
    sxml_byte_view content;
    sxml_source_location location;
} sxml_new_node;

static void sxml_arena_tree_link_child(sxml_arena_tree *arena, sxml_arena_node *node,
                                      uint32_t number) {
    sxml_arena_node *parent = sxml_arena_tree_get_node(arena, arena->open_node);
    node->parent = arena->open_node;
    node->flags |= SXML_ARENA_NODE_HAS_PARENT;
    if ((parent->flags & SXML_ARENA_NODE_HAS_CHILD) != 0) {
        sxml_arena_node *previous = sxml_arena_tree_get_node(arena, parent->last_child);
        previous->next_sibling = number;
        previous->flags |= SXML_ARENA_NODE_HAS_NEXT_SIBLING;
        node->previous_sibling = parent->last_child;
        node->flags |= SXML_ARENA_NODE_HAS_PREVIOUS_SIBLING;
    }
    parent->last_child = number;
    parent->flags |= SXML_ARENA_NODE_HAS_CHILD;
}

/*
 * Adds a node after the last one: as a child of the open node, as an
 * attribute of the header element, or as the parentless root. Location
 * source names must already be copied. Writes the node's number.
 */
static sxml_status sxml_arena_tree_add_node(sxml_arena_tree *arena_tree,
                                            const sxml_new_node *new_node,
                                            uint32_t *node_number) {
    uint32_t maximum = arena_tree->configuration.maximum_node_count;
    if ((maximum != 0 && arena_tree->node_count >= maximum) ||
        arena_tree->node_count >= UINT32_MAX - 1) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    sxml_status status = sxml_arena_tree_reserve_node(arena_tree);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint32_t number = arena_tree->node_count;
    sxml_arena_node *node = sxml_arena_tree_get_node(arena_tree, number);
    *node = (sxml_arena_node){
        .content = new_node->content,
        .node_name = new_node->node_name,
        .namespace_prefix = new_node->namespace_prefix,
        .type_annotation = new_node->type_annotation,
        .parent = 0,
        .last_descendant = number,
        .attribute_count = 0,
        .last_child = 0,
        .previous_sibling = 0,
        .next_sibling = 0,
        .node_kind = (uint8_t)new_node->node_kind,
        .flags = new_node->flags,
    };
    if (new_node->node_kind == SXML_NODE_KIND_ATTRIBUTE &&
        arena_tree->is_in_header) {
        sxml_arena_node *element =
            sxml_arena_tree_get_node(arena_tree, arena_tree->header_element);
        node->parent = arena_tree->header_element;
        node->flags |= SXML_ARENA_NODE_HAS_PARENT;
        element->attribute_count += 1;
    } else if (arena_tree->has_open_node) {
        sxml_arena_tree_link_child(arena_tree, node, number);
    }
    if (arena_tree->configuration.keeps_locations) {
        *sxml_arena_tree_get_location(arena_tree, number) = new_node->location;
    }
    arena_tree->node_count += 1;
    *node_number = number;
    return SXML_STATUS_OK;
}

/* Turns pending text into a text node; empty text makes none (XDM 4.0,
   section 7.5.7.1). */
static sxml_status sxml_arena_tree_flush_text(sxml_arena_tree *arena_tree) {
    if (!sxml_arena_tree_has_pending_text(arena_tree)) {
        return SXML_STATUS_OK;
    }
    /* Reserve first, so that a failure keeps the text pending. */
    sxml_status status = sxml_arena_tree_reserve_node(arena_tree);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    size_t pending_offset = arena_tree->pending_text_offset;
    const sxml_new_node text_node = {
        .node_kind = SXML_NODE_KIND_TEXT,
        .node_name = {.index = 0},
        .namespace_prefix = {.index = 0},
        .type_annotation = {.index = SXML_TYPE_NONE},
        .flags = (uint16_t)((arena_tree->pending_text_is_cdata_section
                                 ? SXML_ARENA_NODE_IS_CDATA_SECTION
                                 : 0U) |
                            (arena_tree->pending_text_disables_output_escaping
                                 ? SXML_ARENA_NODE_DISABLES_OUTPUT_ESCAPING
                                 : 0U)),
        .content = sxml_arena_tree_take_text(arena_tree),
        .location = arena_tree->pending_text_location,
    };
    uint32_t node_number = 0;
    status = sxml_arena_tree_add_node(arena_tree, &text_node, &node_number);
    if (status != SXML_STATUS_OK) {
        arena_tree->pending_text_offset = pending_offset;
    } else {
        arena_tree->pending_text_is_cdata_section = false;
        arena_tree->pending_text_disables_output_escaping = false;
    }
    return status;
}

/* The parentless zero-length text node of a tree whose only events were
   empty text (XDM 4.0, section 7.5.7.1: text nodes may be empty only if
   they have no parent; D163). */
static sxml_status sxml_arena_tree_add_empty_text(sxml_arena_tree *arena_tree) {
    sxml_status status = sxml_arena_tree_reserve_node(arena_tree);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_new_node text_node = {
        .node_kind = SXML_NODE_KIND_TEXT,
        .node_name = {.index = 0},
        .namespace_prefix = {.index = 0},
        .type_annotation = {.index = SXML_TYPE_NONE},
        .flags = 0,
        .content = {.bytes = NULL, .byte_count = 0},
        .location = {.source_name = {.bytes = NULL, .byte_count = 0},
                     .line_number = 0,
                     .column_number = 0,
                     .byte_offset = 0},
    };
    uint32_t node_number = 0;
    return sxml_arena_tree_add_node(arena_tree, &text_node, &node_number);
}

/* ------------------------------------------------- Namespace bindings */

/* Interns a prefix written as text, such as "xml". */
static sxml_status sxml_arena_tree_intern_prefix(
    sxml_arena_tree *arena_tree, sxml_byte_view prefix_text,
    sxml_namespace_prefix_identifier *prefix) {
    return sxml_name_pool_intern_namespace_prefix(arena_tree->name_pool,
                                                  prefix_text, prefix);
}

/* The base list: the xml binding alone. Made on first need. */
static sxml_status sxml_arena_tree_get_base_bindings(
    sxml_arena_tree *arena_tree, sxml_namespace_binding_view *bindings) {
    if (arena_tree->base_bindings.namespace_binding_count == 0) {
        sxml_namespace_prefix_identifier xml_prefix = {.index = 0};
        sxml_status status = sxml_arena_tree_intern_prefix(
            arena_tree, SXML_BYTE_VIEW_FROM_LITERAL("xml"), &xml_prefix);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        void *memory = NULL;
        status = sxml_arena_tree_allocate(
            arena_tree,
            (sxml_allocation_request){
                .byte_count = sizeof(sxml_namespace_binding),
                .alignment = alignof(sxml_namespace_binding)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_namespace_binding *binding = memory;
        *binding = (sxml_namespace_binding){
            .namespace_prefix = xml_prefix,
            .namespace_uri =
                sxml_well_known_namespace_identifier(SXML_NAMESPACE_XML),
        };
        arena_tree->base_bindings = (sxml_namespace_binding_view){
            .namespace_bindings = binding, .namespace_binding_count = 1};
    }
    *bindings = arena_tree->base_bindings;
    return SXML_STATUS_OK;
}

/* The in-scope namespaces the header element inherits. */
static sxml_status sxml_arena_tree_get_inherited_bindings(
    sxml_arena_tree *arena_tree, sxml_namespace_binding_view *bindings) {
    const sxml_arena_node *element =
        sxml_arena_tree_get_node(arena_tree, arena_tree->header_element);
    if ((element->flags & SXML_ARENA_NODE_HAS_PARENT) != 0 &&
        !arena_tree->header_ignores_parent_namespaces) {
        const sxml_arena_node *parent =
            sxml_arena_tree_get_node(arena_tree, element->parent);
        if (parent->node_kind == SXML_NODE_KIND_ELEMENT) {
            *bindings = parent->namespace_bindings;
            return SXML_STATUS_OK;
        }
    }
    return sxml_arena_tree_get_base_bindings(arena_tree, bindings);
}

/* A lookup of one prefix. */
typedef struct sxml_prefix_lookup {
    bool is_found;
    sxml_namespace_uri_identifier namespace_uri;
} sxml_prefix_lookup;

static sxml_prefix_lookup sxml_binding_view_find_prefix(
    sxml_namespace_binding_view bindings,
    sxml_namespace_prefix_identifier prefix) {
    for (size_t binding_index = 0;
         binding_index < bindings.namespace_binding_count; binding_index++) {
        sxml_namespace_binding binding =
            bindings.namespace_bindings[binding_index];
        if (binding.namespace_prefix.index == prefix.index) {
            return (sxml_prefix_lookup){.is_found = true,
                                        .namespace_uri = binding.namespace_uri};
        }
    }
    return (sxml_prefix_lookup){.is_found = false,
                                .namespace_uri = {.index = 0}};
}

static sxml_namespace_binding_view sxml_arena_tree_declared_view(
    const sxml_arena_tree *arena_tree) {
    return (sxml_namespace_binding_view){
        .namespace_bindings = arena_tree->declared_bindings,
        .namespace_binding_count = arena_tree->declared_binding_count};
}

/* The header element's view of all bindings while fixup runs: its declared
   bindings over those it inherits. */
typedef struct sxml_header_scope {
    sxml_namespace_binding_view inherited;
    sxml_namespace_binding_view declared;
} sxml_header_scope;

/* The binding of prefix in scope; an undeclaration counts as absent. */
static sxml_prefix_lookup sxml_header_scope_find(
    const sxml_header_scope *scope, sxml_namespace_prefix_identifier prefix) {
    sxml_prefix_lookup lookup =
        sxml_binding_view_find_prefix(scope->declared, prefix);
    if (!lookup.is_found) {
        lookup = sxml_binding_view_find_prefix(scope->inherited, prefix);
    }
    if (lookup.is_found &&
        lookup.namespace_uri.index == SXML_NAMESPACE_NONE) {
        lookup.is_found = false;
    }
    return lookup;
}

/* Adds a binding to the declared list (growing it in the arena). */
static sxml_status sxml_arena_tree_declare(sxml_arena_tree *arena_tree,
                                           sxml_namespace_binding binding) {
    if (arena_tree->declared_binding_count ==
        arena_tree->declared_binding_capacity) {
        size_t capacity = arena_tree->declared_binding_capacity == 0
                              ? SXML_ARENA_TREE_MINIMUM_DECLARED_CAPACITY
                              : arena_tree->declared_binding_capacity * 2;
        void *memory = NULL;
        sxml_status status = sxml_arena_tree_allocate_array(
            arena_tree,
            (sxml_array_request){
                .element_count = capacity,
                .element_byte_count = sizeof(sxml_namespace_binding),
                .alignment = alignof(sxml_namespace_binding)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (arena_tree->declared_binding_count != 0) {
            memcpy(memory, arena_tree->declared_bindings,
                   arena_tree->declared_binding_count *
                       sizeof(sxml_namespace_binding));
        }
        arena_tree->declared_bindings = memory;
        arena_tree->declared_binding_capacity = capacity;
    }
    arena_tree->declared_bindings[arena_tree->declared_binding_count] = binding;
    arena_tree->declared_binding_count += 1;
    return SXML_STATUS_OK;
}

/* Whether a prefix's text is "xml" or "xmlns". */
typedef struct sxml_reserved_prefix {
    bool is_xml;
    bool is_xmlns;
} sxml_reserved_prefix;

static sxml_status sxml_arena_tree_classify_prefix(
    const sxml_arena_tree *arena_tree,
    sxml_namespace_prefix_identifier prefix,
    sxml_reserved_prefix *reserved) {
    sxml_byte_view text = {.bytes = NULL, .byte_count = 0};
    sxml_status status = sxml_name_pool_get_namespace_prefix(
        arena_tree->name_pool, prefix, &text);
    if (status != SXML_STATUS_OK) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *reserved = (sxml_reserved_prefix){
        .is_xml =
            sxml_byte_view_equals(text, SXML_BYTE_VIEW_FROM_LITERAL("xml")),
        .is_xmlns =
            sxml_byte_view_equals(text, SXML_BYTE_VIEW_FROM_LITERAL("xmlns")),
    };
    return SXML_STATUS_OK;
}

/*
 * Makes a prefix no binding in scope uses: ns0, ns1, ... (XSLT 4.0, section
 * 5.7.3 leaves the choice to the implementation).
 */
static sxml_status sxml_arena_tree_generate_prefix(
    sxml_arena_tree *arena_tree, const sxml_header_scope *scope,
    sxml_namespace_prefix_identifier *prefix) {
    for (;;) {
        uint8_t text[16] = {'n', 's'};
        uint8_t digits[10];
        size_t digit_count = 0;
        uint32_t number = arena_tree->generated_prefix_count;
        do {
            digits[digit_count] = (uint8_t)('0' + number % 10);
            digit_count += 1;
            number /= 10;
        } while (number != 0);
        for (size_t digit_index = 0; digit_index < digit_count; digit_index++) {
            text[2 + digit_index] = digits[digit_count - 1 - digit_index];
        }
        arena_tree->generated_prefix_count += 1;
        sxml_namespace_prefix_identifier candidate = {.index = 0};
        sxml_status status = sxml_arena_tree_intern_prefix(
            arena_tree,
            (sxml_byte_view){.bytes = text, .byte_count = 2 + digit_count},
            &candidate);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (!sxml_binding_view_find_prefix(scope->declared, candidate)
                 .is_found &&
            !sxml_binding_view_find_prefix(scope->inherited, candidate)
                 .is_found) {
            *prefix = candidate;
            return SXML_STATUS_OK;
        }
    }
}

/* A name to give a binding to during fixup. */
typedef struct sxml_fixup_name {
    sxml_namespace_uri_identifier namespace_uri;
    /* in/out: the prefix, changed when another must be used. */
    sxml_namespace_prefix_identifier *namespace_prefix;
    /* Attributes in a namespace need a non-empty prefix. */
    bool needs_prefix;
} sxml_fixup_name;

/*
 * A prefix in scope bound to namespace_uri (not the default namespace when
 * needs_prefix), declared bindings first; false when there is none.
 */
static bool sxml_header_scope_find_uri(const sxml_header_scope *scope,
                                       const sxml_fixup_name *name,
                                       sxml_namespace_prefix_identifier *prefix) {
    const sxml_namespace_binding_view views[2] = {scope->declared,
                                                  scope->inherited};
    for (size_t view_index = 0; view_index < 2; view_index++) {
        sxml_namespace_binding_view view = views[view_index];
        for (size_t binding_index = 0;
             binding_index < view.namespace_binding_count; binding_index++) {
            sxml_namespace_binding binding =
                view.namespace_bindings[binding_index];
            if (binding.namespace_uri.index != name->namespace_uri.index ||
                (name->needs_prefix && binding.namespace_prefix.index == 0)) {
                continue;
            }
            /* An inherited prefix the element redeclares is not bound to
               this URI here. */
            sxml_prefix_lookup lookup =
                sxml_header_scope_find(scope, binding.namespace_prefix);
            if (lookup.is_found &&
                lookup.namespace_uri.index == name->namespace_uri.index) {
                *prefix = binding.namespace_prefix;
                return true;
            }
        }
    }
    return false;
}

/*
 * Namespace fixup for one name in a namespace (XSLT 4.0, section 5.7.3):
 * keep its prefix when it is bound to the name's URI, bind it when the
 * element has not declared it otherwise, else use another prefix bound to
 * the URI or a generated one. Every prefix a name uses ends up declared,
 * so a later name cannot rebind it.
 */
static sxml_status sxml_arena_tree_fix_name(sxml_arena_tree *arena_tree,
                                            const sxml_fixup_name *name) {
    sxml_header_scope scope = {
        .inherited = {.namespace_bindings = NULL, .namespace_binding_count = 0},
        .declared = sxml_arena_tree_declared_view(arena_tree)};
    sxml_status status =
        sxml_arena_tree_get_inherited_bindings(arena_tree, &scope.inherited);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_namespace_prefix_identifier prefix = *name->namespace_prefix;
    bool prefix_is_usable = !name->needs_prefix || prefix.index != 0;
    if (prefix_is_usable) {
        sxml_prefix_lookup declared =
            sxml_binding_view_find_prefix(scope.declared, prefix);
        if (declared.is_found &&
            declared.namespace_uri.index == name->namespace_uri.index) {
            return SXML_STATUS_OK;
        }
        if (!declared.is_found) {
            /* Bound by inheritance or not at all: declaring it here keeps
               or makes the binding and reserves the prefix. */
            return sxml_arena_tree_declare(
                arena_tree,
                (sxml_namespace_binding){.namespace_prefix = prefix,
                                         .namespace_uri = name->namespace_uri});
        }
    }
    sxml_namespace_prefix_identifier other_prefix = {.index = 0};
    if (sxml_header_scope_find_uri(&scope, name, &other_prefix)) {
        sxml_prefix_lookup declared =
            sxml_binding_view_find_prefix(scope.declared, other_prefix);
        if (!declared.is_found) {
            status = sxml_arena_tree_declare(
                arena_tree, (sxml_namespace_binding){
                                .namespace_prefix = other_prefix,
                                .namespace_uri = name->namespace_uri});
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        *name->namespace_prefix = other_prefix;
        return SXML_STATUS_OK;
    }
    status = sxml_arena_tree_generate_prefix(arena_tree, &scope, &other_prefix);
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_declare(
            arena_tree,
            (sxml_namespace_binding){.namespace_prefix = other_prefix,
                                     .namespace_uri = name->namespace_uri});
    }
    if (status == SXML_STATUS_OK) {
        *name->namespace_prefix = other_prefix;
    }
    return status;
}

/* The namespace URI of an interned name. */
static sxml_status sxml_arena_tree_get_name_uri(
    const sxml_arena_tree *arena_tree, sxml_name_identifier name,
    sxml_namespace_uri_identifier *namespace_uri) {
    sxml_name_parts parts = {.namespace_uri = {.index = 0},
                             .local_name = {.bytes = NULL, .byte_count = 0}};
    if (sxml_name_pool_get_name_parts(arena_tree->name_pool, name, &parts) !=
        SXML_STATUS_OK) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *namespace_uri = parts.namespace_uri;
    return SXML_STATUS_OK;
}

/* Fixup for the header element's own name. */
static sxml_status sxml_arena_tree_fix_element_name(
    sxml_arena_tree *arena_tree, sxml_arena_node *element) {
    sxml_namespace_uri_identifier namespace_uri = {.index = 0};
    sxml_status status = sxml_arena_tree_get_name_uri(
        arena_tree, element->node_name, &namespace_uri);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (namespace_uri.index != SXML_NAMESPACE_NONE) {
        return sxml_arena_tree_fix_name(
            arena_tree,
            &(sxml_fixup_name){.namespace_uri = namespace_uri,
                               .namespace_prefix = &element->namespace_prefix,
                               .needs_prefix = false});
    }
    /* A name in no namespace has no prefix, and the default namespace
       must be undeclared for it (XSLT 4.0, section 5.7.3; XQuery 4.0:
       XQDY0102 when the element itself declares a default namespace). */
    element->namespace_prefix = (sxml_namespace_prefix_identifier){.index = 0};
    const sxml_namespace_prefix_identifier default_prefix = {.index = 0};
    sxml_prefix_lookup declared = sxml_binding_view_find_prefix(
        sxml_arena_tree_declared_view(arena_tree), default_prefix);
    if (declared.is_found) {
        return declared.namespace_uri.index == SXML_NAMESPACE_NONE
                   ? SXML_STATUS_OK
                   : sxml_arena_tree_report(
                         arena_tree, &sxml_arena_tree_conflicting_binding_error);
    }
    sxml_namespace_binding_view inherited = {.namespace_bindings = NULL,
                                             .namespace_binding_count = 0};
    status = sxml_arena_tree_get_inherited_bindings(arena_tree, &inherited);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!sxml_binding_view_find_prefix(inherited, default_prefix).is_found) {
        return SXML_STATUS_OK;
    }
    return sxml_arena_tree_declare(
        arena_tree,
        (sxml_namespace_binding){.namespace_prefix = default_prefix,
                                 .namespace_uri = {.index = SXML_NAMESPACE_NONE}});
}

/* Fixup for the attributes of the header element. */
static sxml_status sxml_arena_tree_fix_attribute_names(
    sxml_arena_tree *arena_tree, uint32_t attribute_count) {
    for (uint32_t attribute_offset = 1; attribute_offset <= attribute_count;
         attribute_offset++) {
        sxml_arena_node *attribute = sxml_arena_tree_get_node(
            arena_tree, arena_tree->header_element + attribute_offset);
        sxml_namespace_uri_identifier namespace_uri = {.index = 0};
        sxml_status status = sxml_arena_tree_get_name_uri(
            arena_tree, attribute->node_name, &namespace_uri);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (namespace_uri.index == SXML_NAMESPACE_NONE) {
            attribute->namespace_prefix =
                (sxml_namespace_prefix_identifier){.index = 0};
            continue;
        }
        status = sxml_arena_tree_fix_name(
            arena_tree,
            &(sxml_fixup_name){.namespace_uri = namespace_uri,
                               .namespace_prefix = &attribute->namespace_prefix,
                               .needs_prefix = true});
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    return SXML_STATUS_OK;
}

/* True when a declared binding changes what is inherited. */
static bool sxml_arena_tree_declaration_changes_scope(
    sxml_namespace_binding_view inherited, sxml_namespace_binding declared) {
    sxml_prefix_lookup lookup =
        sxml_binding_view_find_prefix(inherited, declared.namespace_prefix);
    if (!lookup.is_found) {
        return declared.namespace_uri.index != SXML_NAMESPACE_NONE;
    }
    return lookup.namespace_uri.index != declared.namespace_uri.index;
}

/*
 * Gives the header element its in-scope namespace list: the inherited list
 * when nothing changes it, otherwise a new list, inherited bindings first
 * (replaced or removed by declarations) then new prefixes, in declaration
 * order. The order is stable, so namespace numbers are too.
 */
static sxml_status sxml_arena_tree_make_scope(sxml_arena_tree *arena_tree,
                                              sxml_arena_node *element) {
    sxml_namespace_binding_view inherited = {.namespace_bindings = NULL,
                                             .namespace_binding_count = 0};
    sxml_status status =
        sxml_arena_tree_get_inherited_bindings(arena_tree, &inherited);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_namespace_binding_view declared =
        sxml_arena_tree_declared_view(arena_tree);
    bool changes_scope = false;
    for (size_t declared_index = 0;
         declared_index < declared.namespace_binding_count; declared_index++) {
        changes_scope = changes_scope ||
                        sxml_arena_tree_declaration_changes_scope(
                            inherited,
                            declared.namespace_bindings[declared_index]);
    }
    if (!changes_scope) {
        element->namespace_bindings = inherited;
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    status = sxml_arena_tree_allocate_array(
        arena_tree,
        (sxml_array_request){
            .element_count = inherited.namespace_binding_count +
                             declared.namespace_binding_count,
            .element_byte_count = sizeof(sxml_namespace_binding),
            .alignment = alignof(sxml_namespace_binding)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_namespace_binding *bindings = memory;
    size_t binding_count = 0;
    for (size_t inherited_index = 0;
         inherited_index < inherited.namespace_binding_count;
         inherited_index++) {
        sxml_namespace_binding binding =
            inherited.namespace_bindings[inherited_index];
        sxml_prefix_lookup lookup =
            sxml_binding_view_find_prefix(declared, binding.namespace_prefix);
        if (lookup.is_found) {
            binding.namespace_uri = lookup.namespace_uri;
        }
        if (binding.namespace_uri.index != SXML_NAMESPACE_NONE) {
            bindings[binding_count] = binding;
            binding_count += 1;
        }
    }
    for (size_t declared_index = 0;
         declared_index < declared.namespace_binding_count; declared_index++) {
        sxml_namespace_binding binding =
            declared.namespace_bindings[declared_index];
        if (binding.namespace_uri.index != SXML_NAMESPACE_NONE &&
            !sxml_binding_view_find_prefix(inherited, binding.namespace_prefix)
                 .is_found) {
            bindings[binding_count] = binding;
            binding_count += 1;
        }
    }
    element->namespace_bindings = (sxml_namespace_binding_view){
        .namespace_bindings = bindings, .namespace_binding_count = binding_count};
    arena_tree->has_extended_namespace_bindings |= binding_count > 1;
    return SXML_STATUS_OK;
}

/* Ends the header of the open element: fixup, then its namespace list. */
static sxml_status sxml_arena_tree_close_header(sxml_arena_tree *arena_tree) {
    if (!arena_tree->is_in_header) {
        return SXML_STATUS_OK;
    }
    sxml_arena_node *element =
        sxml_arena_tree_get_node(arena_tree, arena_tree->header_element);
    sxml_status status = sxml_arena_tree_fix_element_name(arena_tree, element);
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_fix_attribute_names(arena_tree,
                                                     element->attribute_count);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_make_scope(arena_tree, element);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    arena_tree->is_in_header = false;
    arena_tree->declared_binding_count = 0;
    arena_tree->has_attribute_index = false;
    return SXML_STATUS_OK;
}

/* Ends the header and the pending text before a content event. */
static sxml_status sxml_arena_tree_prepare_content(
    sxml_arena_tree *arena_tree) {
    sxml_status status = sxml_arena_tree_close_header(arena_tree);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_arena_tree_flush_text(arena_tree);
}

/* ---------------------------------------------------- Attribute index */

static size_t sxml_arena_tree_attribute_slot(sxml_name_identifier name,
                                             size_t slot_count) {
    /* Fibonacci hashing spreads the dense name identifiers. */
    uint32_t hash = name.index * 2654435769U;
    return (size_t)hash & (slot_count - 1);
}

/* Enters attribute offset (from 1) into the index; the index has room. */
static void sxml_arena_tree_index_attribute(sxml_arena_tree *arena_tree,
                                            uint32_t attribute_offset) {
    const sxml_arena_node *attribute = sxml_arena_tree_get_node(
        arena_tree, arena_tree->header_element + attribute_offset);
    size_t slot_count = arena_tree->active_attribute_slot_count;
    size_t slot =
        sxml_arena_tree_attribute_slot(attribute->node_name, slot_count);
    while (arena_tree->attribute_slots[slot] != 0) {
        slot = (slot + 1) & (slot_count - 1);
    }
    arena_tree->attribute_slots[slot] = attribute_offset;
}

/*
 * Makes sure the hash index holds attribute_count attributes at most half
 * full, rebuilding it from the attribute nodes when it grows.
 */
static sxml_status sxml_arena_tree_prepare_attribute_index(
    sxml_arena_tree *arena_tree, uint32_t attribute_count) {
    size_t needed_slot_count = SXML_ARENA_TREE_MINIMUM_ATTRIBUTE_SLOT_COUNT;
    while (needed_slot_count < (size_t)attribute_count * 2) {
        needed_slot_count *= 2;
    }
    if (arena_tree->has_attribute_index &&
        arena_tree->active_attribute_slot_count >= needed_slot_count) {
        return SXML_STATUS_OK;
    }
    if (arena_tree->attribute_slot_capacity < needed_slot_count) {
        void *memory = NULL;
        sxml_status status = sxml_arena_tree_allocate_array(
            arena_tree,
            (sxml_array_request){.element_count = needed_slot_count,
                                 .element_byte_count = sizeof(uint32_t),
                                 .alignment = alignof(uint32_t)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        arena_tree->attribute_slots = memory;
        arena_tree->attribute_slot_capacity = needed_slot_count;
    }
    arena_tree->active_attribute_slot_count = needed_slot_count;
    memset(arena_tree->attribute_slots, 0,
           needed_slot_count * sizeof(uint32_t));
    const sxml_arena_node *element =
        sxml_arena_tree_get_node(arena_tree, arena_tree->header_element);
    for (uint32_t attribute_offset = 1;
         attribute_offset <= element->attribute_count; attribute_offset++) {
        sxml_arena_tree_index_attribute(arena_tree, attribute_offset);
    }
    arena_tree->has_attribute_index = true;
    return SXML_STATUS_OK;
}

/* The attribute of the header element named name, if there is one. */
typedef struct sxml_attribute_lookup {
    bool is_found;
    uint32_t node_number;
} sxml_attribute_lookup;

static sxml_attribute_lookup sxml_arena_tree_find_attribute(
    const sxml_arena_tree *arena_tree, sxml_name_identifier name) {
    const sxml_arena_node *element =
        sxml_arena_tree_get_node(arena_tree, arena_tree->header_element);
    if (!arena_tree->has_attribute_index) {
        for (uint32_t attribute_offset = 1;
             attribute_offset <= element->attribute_count; attribute_offset++) {
            uint32_t node_number = arena_tree->header_element + attribute_offset;
            if (sxml_arena_tree_get_node(arena_tree, node_number)
                    ->node_name.index == name.index) {
                return (sxml_attribute_lookup){.is_found = true,
                                               .node_number = node_number};
            }
        }
        return (sxml_attribute_lookup){.is_found = false, .node_number = 0};
    }
    size_t slot_count = arena_tree->active_attribute_slot_count;
    size_t slot = sxml_arena_tree_attribute_slot(name, slot_count);
    while (arena_tree->attribute_slots[slot] != 0) {
        uint32_t node_number =
            arena_tree->header_element + arena_tree->attribute_slots[slot];
        if (sxml_arena_tree_get_node(arena_tree, node_number)
                ->node_name.index == name.index) {
            return (sxml_attribute_lookup){.is_found = true,
                                           .node_number = node_number};
        }
        slot = (slot + 1) & (slot_count - 1);
    }
    return (sxml_attribute_lookup){.is_found = false, .node_number = 0};
}

/* ------------------------------------------------------ Builder events */

/* The ID and nilled properties of a node (XDM 4.0, sections 7.6.8 to
   7.6.10). */
typedef struct sxml_node_properties {
    bool is_id;
    bool is_idrefs;
    bool is_nilled;
} sxml_node_properties;

static uint16_t sxml_arena_tree_flags_of(sxml_node_properties properties) {
    return (uint16_t)((properties.is_id ? SXML_ARENA_NODE_IS_ID : 0U) |
                     (properties.is_idrefs ? SXML_ARENA_NODE_IS_IDREFS : 0U) |
                     (properties.is_nilled ? SXML_ARENA_NODE_IS_NILLED : 0U));
}

static sxml_arena_tree *sxml_arena_tree_from_state(void *state) {
    return state;
}

static sxml_type_identifier sxml_type_or_default(
    sxml_type_identifier type_annotation, sxml_builtin_type default_type) {
    if (type_annotation.index == SXML_TYPE_NONE) {
        return sxml_builtin_type_identifier(default_type);
    }
    return type_annotation;
}

static sxml_status sxml_arena_tree_start_document(
    void *state, const sxml_document_start_event *event) {
    sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    if (arena_tree->phase != SXML_ARENA_TREE_PHASE_EMPTY) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_byte_view document_uri = {.bytes = NULL, .byte_count = 0};
    sxml_byte_view base_uri = {.bytes = NULL, .byte_count = 0};
    sxml_new_node document = {
        .node_kind = SXML_NODE_KIND_DOCUMENT,
        .node_name = {.index = 0},
        .namespace_prefix = {.index = 0},
        .type_annotation = {.index = SXML_TYPE_NONE},
        .flags = 0,
        .content = {.bytes = NULL, .byte_count = 0},
        .location = {.source_name = {.bytes = NULL, .byte_count = 0},
                     .line_number = 0,
                     .column_number = 0,
                     .byte_offset = 0},
    };
    sxml_status status = sxml_arena_tree_copy_text(
        arena_tree, event->document_uri, &document_uri);
    if (status == SXML_STATUS_OK) {
        status =
            sxml_arena_tree_copy_text(arena_tree, event->base_uri, &base_uri);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_copy_location(arena_tree, &event->location,
                                               &document.location);
    }
    uint32_t node_number = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_add_node(arena_tree, &document, &node_number);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    arena_tree->document_uri = document_uri;
    arena_tree->base_uri = base_uri;
    arena_tree->has_open_node = true;
    arena_tree->open_node = node_number;
    arena_tree->phase = SXML_ARENA_TREE_PHASE_BUILDING;
    return SXML_STATUS_OK;
}

/* True when the open node exists and has kind node_kind. */
static bool sxml_arena_tree_open_node_is(const sxml_arena_tree *arena_tree,
                                         sxml_node_kind node_kind) {
    return arena_tree->phase == SXML_ARENA_TREE_PHASE_BUILDING &&
           arena_tree->has_open_node &&
           sxml_arena_tree_get_node(arena_tree, arena_tree->open_node)
                   ->node_kind == (uint8_t)node_kind;
}

/* Ends the open node: its subtree is complete. */
static void sxml_arena_tree_end_open_node(sxml_arena_tree *arena_tree) {
    sxml_arena_node *node =
        sxml_arena_tree_get_node(arena_tree, arena_tree->open_node);
    node->last_descendant = arena_tree->node_count - 1;
    if ((node->flags & SXML_ARENA_NODE_HAS_PARENT) != 0) {
        arena_tree->open_node = node->parent;
    } else {
        arena_tree->has_open_node = false;
        arena_tree->phase = SXML_ARENA_TREE_PHASE_COMPLETE;
    }
}

static sxml_status sxml_arena_tree_end_document(void *state) {
    sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    if (!sxml_arena_tree_open_node_is(arena_tree, SXML_NODE_KIND_DOCUMENT)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_status status = sxml_arena_tree_flush_text(arena_tree);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_arena_tree_end_open_node(arena_tree);
    return SXML_STATUS_OK;
}

/* True when a content node (element, text, ...) may come now, as the root
   or as a child of the open node. */
static bool sxml_arena_tree_accepts_content(const sxml_arena_tree *arena_tree) {
    return arena_tree->phase == SXML_ARENA_TREE_PHASE_EMPTY ||
           (arena_tree->phase == SXML_ARENA_TREE_PHASE_BUILDING &&
            arena_tree->has_open_node);
}

/* Keeps the entity base URI of an element (XML 1.0, 4.2.2; D210). */
static sxml_status sxml_arena_tree_keep_entity_base_uri(sxml_arena_tree *arena_tree,
                                                        sxml_arena_entity_base_uri kept) {
    void *memory = NULL;
    sxml_status status = sxml_arena_tree_allocate(
        arena_tree,
        (sxml_allocation_request){.byte_count = sizeof(sxml_arena_entity_base_uri),
                                  .alignment = alignof(sxml_arena_entity_base_uri)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_arena_entity_base_uri *copy = memory;
    *copy = kept;
    status = sxml_arena_tree_copy_text(arena_tree, kept.base_uri, &copy->base_uri);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    copy->next_base_uri = arena_tree->newest_base_uri;
    arena_tree->newest_base_uri = copy;
    return SXML_STATUS_OK;
}

static sxml_status sxml_arena_tree_start_element(
    void *state, const sxml_element_start_event *event) {
    sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    if (!sxml_arena_tree_accepts_content(arena_tree)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    uint32_t maximum_depth = arena_tree->configuration.maximum_depth;
    if (maximum_depth != 0 && arena_tree->element_depth >= maximum_depth) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    sxml_namespace_uri_identifier namespace_uri = {.index = 0};
    sxml_status status = sxml_arena_tree_get_name_uri(
        arena_tree, event->element_name, &namespace_uri);
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_prepare_content(arena_tree);
    }
    sxml_new_node element = {
        .node_kind = SXML_NODE_KIND_ELEMENT,
        .node_name = event->element_name,
        .namespace_prefix = event->namespace_prefix,
        .type_annotation =
            sxml_type_or_default(event->type_annotation, SXML_TYPE_XS_UNTYPED),
        .flags = sxml_arena_tree_flags_of(
            (sxml_node_properties){.is_id = event->is_id,
                                   .is_idrefs = event->is_idrefs,
                                   .is_nilled = event->is_nilled}),
        .content = {.bytes = NULL, .byte_count = 0},
        .location = {.source_name = {.bytes = NULL, .byte_count = 0},
                     .line_number = 0,
                     .column_number = 0,
                     .byte_offset = 0},
    };
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_copy_location(arena_tree, &event->location,
                                               &element.location);
    }
    uint32_t node_number = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_add_node(arena_tree, &element, &node_number);
    }
    if (status == SXML_STATUS_OK && event->entity_base_uri.byte_count != 0) {
        status = sxml_arena_tree_keep_entity_base_uri(
            arena_tree, (sxml_arena_entity_base_uri){.node_number = node_number,
                                                     .base_uri = event->entity_base_uri,
                                                     .next_base_uri = NULL});
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    arena_tree->has_open_node = true;
    arena_tree->open_node = node_number;
    arena_tree->element_depth += 1;
    arena_tree->is_in_header = true;
    arena_tree->header_element = node_number;
    arena_tree->header_ignores_parent_namespaces =
        event->ignores_parent_namespaces;
    arena_tree->declared_binding_count = 0;
    arena_tree->has_attribute_index = false;
    arena_tree->phase = SXML_ARENA_TREE_PHASE_BUILDING;
    return SXML_STATUS_OK;
}

/*
 * Checks a binding against the reserved prefixes and namespaces (Namespaces
 * in XML 1.0, section 3: xml only with its namespace, xmlns never; XQuery
 * 4.0 XQDY0101). Writes which reserved prefix the binding has.
 */
static sxml_status sxml_arena_tree_check_binding(
    const sxml_arena_tree *arena_tree, sxml_namespace_binding binding,
    sxml_reserved_prefix *reserved_prefix) {
    sxml_reserved_prefix reserved = {.is_xml = false, .is_xmlns = false};
    sxml_status status = sxml_arena_tree_classify_prefix(
        arena_tree, binding.namespace_prefix, &reserved);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    bool is_xml_namespace = binding.namespace_uri.index == SXML_NAMESPACE_XML;
    if (reserved.is_xmlns ||
        binding.namespace_uri.index == SXML_NAMESPACE_XMLNS ||
        reserved.is_xml != is_xml_namespace) {
        return sxml_arena_tree_report(arena_tree,
                                      &sxml_arena_tree_reserved_binding_error);
    }
    *reserved_prefix = reserved;
    return SXML_STATUS_OK;
}

/*
 * A namespace binding sent before anything else is a parentless namespace
 * node (XQuery 4.0, section 5.7.3.7 "Computed Namespace Constructors"): the
 * one stored namespace node a tree may have, its root (D98). Its name is
 * the prefix as a name in no namespace, 0 for the default namespace; its
 * content is the namespace URI, which must not be empty.
 */
static sxml_status sxml_arena_tree_add_parentless_namespace(
    sxml_arena_tree *arena_tree, const sxml_namespace_binding *namespace_binding) {
    sxml_reserved_prefix reserved = {.is_xml = false, .is_xmlns = false};
    sxml_status status = sxml_arena_tree_check_binding(
        arena_tree, *namespace_binding, &reserved);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (namespace_binding->namespace_uri.index == SXML_NAMESPACE_NONE) {
        return sxml_arena_tree_report(arena_tree,
                                      &sxml_arena_tree_reserved_binding_error);
    }
    sxml_byte_view prefix_text = {.bytes = NULL, .byte_count = 0};
    sxml_byte_view uri_text = {.bytes = NULL, .byte_count = 0};
    status = sxml_name_pool_get_namespace_prefix(
        arena_tree->name_pool, namespace_binding->namespace_prefix, &prefix_text);
    if (status == SXML_STATUS_OK) {
        status = sxml_name_pool_get_namespace_uri(
            arena_tree->name_pool, namespace_binding->namespace_uri, &uri_text);
    }
    if (status != SXML_STATUS_OK) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_name_identifier node_name = {.index = 0};
    if (prefix_text.byte_count > 0) {
        status = sxml_name_pool_intern_name(
            arena_tree->name_pool,
            &(sxml_name_request){.namespace_uri = sxml_well_known_namespace_identifier(
                                     SXML_NAMESPACE_NONE),
                                 .local_name = prefix_text},
            &node_name);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    sxml_new_node namespace_node = {
        .node_kind = SXML_NODE_KIND_NAMESPACE,
        .node_name = node_name,
        .namespace_prefix = {.index = 0},
        .type_annotation = {.index = SXML_TYPE_NONE},
        .flags = 0,
        .content = {.bytes = NULL, .byte_count = 0},
        .location = {.source_name = {.bytes = NULL, .byte_count = 0},
                     .line_number = 0,
                     .column_number = 0,
                     .byte_offset = 0},
    };
    status = sxml_arena_tree_copy_text(arena_tree, uri_text,
                                       &namespace_node.content);
    uint32_t node_number = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_add_node(arena_tree, &namespace_node, &node_number);
    }
    if (status == SXML_STATUS_OK) {
        arena_tree->phase = SXML_ARENA_TREE_PHASE_COMPLETE;
    }
    return status;
}

static sxml_status sxml_arena_tree_add_namespace_binding(
    void *state, const sxml_namespace_binding *namespace_binding) {
    sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    if (arena_tree->phase == SXML_ARENA_TREE_PHASE_EMPTY) {
        return sxml_arena_tree_add_parentless_namespace(arena_tree,
                                                        namespace_binding);
    }
    if (arena_tree->phase != SXML_ARENA_TREE_PHASE_BUILDING ||
        !arena_tree->is_in_header) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_reserved_prefix reserved = {.is_xml = false, .is_xmlns = false};
    sxml_status status = sxml_arena_tree_check_binding(
        arena_tree, *namespace_binding, &reserved);
    /* The xml binding is implicit in every element and not declared. */
    if (status != SXML_STATUS_OK || reserved.is_xml) {
        return status;
    }
    sxml_prefix_lookup declared = sxml_binding_view_find_prefix(
        sxml_arena_tree_declared_view(arena_tree),
        namespace_binding->namespace_prefix);
    if (declared.is_found) {
        return declared.namespace_uri.index ==
                       namespace_binding->namespace_uri.index
                   ? SXML_STATUS_OK
                   : sxml_arena_tree_report(
                         arena_tree, &sxml_arena_tree_conflicting_binding_error);
    }
    return sxml_arena_tree_declare(arena_tree, *namespace_binding);
}

/* Replaces an earlier attribute in place (XSLT 4.0, section 5.7.1). */
static void sxml_arena_tree_replace_attribute(sxml_arena_tree *arena_tree,
                                              uint32_t node_number,
                                              const sxml_new_node *attribute) {
    sxml_arena_node *node = sxml_arena_tree_get_node(arena_tree, node_number);
    node->content = attribute->content;
    node->namespace_prefix = attribute->namespace_prefix;
    node->type_annotation = attribute->type_annotation;
    node->flags = (uint16_t)((node->flags & SXML_ARENA_NODE_HAS_PARENT) |
                            attribute->flags);
    if (arena_tree->configuration.keeps_locations) {
        *sxml_arena_tree_get_location(arena_tree, node_number) =
            attribute->location;
    }
}

static sxml_status sxml_arena_tree_add_attribute(
    void *state, const sxml_attribute_event *event) {
    sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    bool is_parentless = arena_tree->phase == SXML_ARENA_TREE_PHASE_EMPTY;
    if (!is_parentless && (arena_tree->phase != SXML_ARENA_TREE_PHASE_BUILDING ||
                           !arena_tree->is_in_header)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_namespace_uri_identifier namespace_uri = {.index = 0};
    sxml_status status = sxml_arena_tree_get_name_uri(
        arena_tree, event->attribute_name, &namespace_uri);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (namespace_uri.index == SXML_NAMESPACE_XMLNS) {
        return sxml_arena_tree_report(arena_tree,
                                      &sxml_arena_tree_xmlns_attribute_error);
    }
    sxml_attribute_lookup duplicate = {.is_found = false, .node_number = 0};
    if (!is_parentless) {
        duplicate =
            sxml_arena_tree_find_attribute(arena_tree, event->attribute_name);
        if (duplicate.is_found && arena_tree->configuration
                                          .duplicate_attribute_policy ==
                                      SXML_DUPLICATE_ATTRIBUTE_POLICY_REJECT) {
            return sxml_arena_tree_report(
                arena_tree, &sxml_arena_tree_duplicate_attribute_error);
        }
    }
    sxml_new_node attribute = {
        .node_kind = SXML_NODE_KIND_ATTRIBUTE,
        .node_name = event->attribute_name,
        .namespace_prefix = event->namespace_prefix,
        .type_annotation = sxml_type_or_default(event->type_annotation,
                                                SXML_TYPE_XS_UNTYPED_ATOMIC),
        .flags = sxml_arena_tree_flags_of(
            (sxml_node_properties){.is_id = event->is_id,
                                   .is_idrefs = event->is_idrefs,
                                   .is_nilled = false}),
        .content = {.bytes = NULL, .byte_count = 0},
        .location = {.source_name = {.bytes = NULL, .byte_count = 0},
                     .line_number = 0,
                     .column_number = 0,
                     .byte_offset = 0},
    };
    uint32_t attribute_count =
        is_parentless
            ? 0
            : sxml_arena_tree_get_node(arena_tree, arena_tree->header_element)
                  ->attribute_count;
    if (!is_parentless && !duplicate.is_found &&
        attribute_count + 1 > SXML_ARENA_TREE_ATTRIBUTE_SCAN_LIMIT) {
        status = sxml_arena_tree_prepare_attribute_index(arena_tree,
                                                         attribute_count + 1);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_copy_text(arena_tree, event->attribute_value,
                                           &attribute.content);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_copy_location(arena_tree, &event->location,
                                               &attribute.location);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (duplicate.is_found) {
        sxml_arena_tree_replace_attribute(arena_tree, duplicate.node_number,
                                          &attribute);
        return SXML_STATUS_OK;
    }
    uint32_t node_number = 0;
    status = sxml_arena_tree_add_node(arena_tree, &attribute, &node_number);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (is_parentless) {
        arena_tree->phase = SXML_ARENA_TREE_PHASE_COMPLETE;
    } else if (arena_tree->has_attribute_index) {
        sxml_arena_tree_index_attribute(arena_tree,
                                        node_number - arena_tree->header_element);
    }
    return SXML_STATUS_OK;
}

static sxml_status sxml_arena_tree_end_element(void *state) {
    sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    if (!sxml_arena_tree_open_node_is(arena_tree, SXML_NODE_KIND_ELEMENT)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_status status = sxml_arena_tree_prepare_content(arena_tree);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    arena_tree->element_depth -= 1;
    sxml_arena_tree_end_open_node(arena_tree);
    return SXML_STATUS_OK;
}

static sxml_status sxml_arena_tree_add_text(void *state,
                                            const sxml_text_event *event) {
    sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    if (arena_tree->phase != SXML_ARENA_TREE_PHASE_TOP_TEXT &&
        !sxml_arena_tree_accepts_content(arena_tree)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_status status = sxml_arena_tree_close_header(arena_tree);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (arena_tree->phase == SXML_ARENA_TREE_PHASE_EMPTY) {
        arena_tree->phase = SXML_ARENA_TREE_PHASE_TOP_TEXT;
    }
    if (event->text.byte_count == 0) {
        return SXML_STATUS_OK;
    }
    /* Inside a parent, text that differs in disables_output_escaping
       starts a node of its own: the property belongs to each character
       (XSLT 4.0, section 26.1.8; D188). So does text that differs in
       asking for CDATA sections, which XSLT asks only in final output
       state (11.4.3 leaves the effect implementation-defined; D274).
       Parentless text keeps one node. */
    if (sxml_arena_tree_has_pending_text(arena_tree) &&
        arena_tree->phase != SXML_ARENA_TREE_PHASE_TOP_TEXT &&
        (event->disables_output_escaping != arena_tree->pending_text_disables_output_escaping ||
         event->is_cdata_section != arena_tree->pending_text_is_cdata_section)) {
        status = sxml_arena_tree_flush_text(arena_tree);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if (!sxml_arena_tree_has_pending_text(arena_tree)) {
        /* A run's node is located where its first text is. The source name
           is copied before the run starts, so it is not part of it. */
        status = sxml_arena_tree_copy_location(
            arena_tree, &event->location, &arena_tree->pending_text_location);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    status = sxml_arena_tree_append_text(arena_tree, event->text);
    if (status == SXML_STATUS_OK && event->is_cdata_section) {
        arena_tree->pending_text_is_cdata_section = true;
    }
    if (status == SXML_STATUS_OK && event->disables_output_escaping) {
        arena_tree->pending_text_disables_output_escaping = true;
    }
    return status;
}

/* Adds a comment or processing-instruction node as root or child. */
static sxml_status sxml_arena_tree_add_leaf(sxml_arena_tree *arena_tree,
                                            sxml_new_node *leaf,
                                            const sxml_source_location *location) {
    if (!sxml_arena_tree_accepts_content(arena_tree)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_status status = sxml_arena_tree_prepare_content(arena_tree);
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_copy_text(arena_tree, leaf->content,
                                           &leaf->content);
    }
    if (status == SXML_STATUS_OK) {
        status =
            sxml_arena_tree_copy_location(arena_tree, location, &leaf->location);
    }
    uint32_t node_number = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_add_node(arena_tree, leaf, &node_number);
    }
    if (status == SXML_STATUS_OK &&
        arena_tree->phase == SXML_ARENA_TREE_PHASE_EMPTY) {
        arena_tree->phase = SXML_ARENA_TREE_PHASE_COMPLETE;
    }
    return status;
}

static sxml_status sxml_arena_tree_add_comment(
    void *state, const sxml_comment_event *event) {
    sxml_new_node comment = {
        .node_kind = SXML_NODE_KIND_COMMENT,
        .node_name = {.index = 0},
        .namespace_prefix = {.index = 0},
        .type_annotation = {.index = SXML_TYPE_NONE},
        .flags = 0,
        .content = event->comment,
        .location = {.source_name = {.bytes = NULL, .byte_count = 0},
                     .line_number = 0,
                     .column_number = 0,
                     .byte_offset = 0},
    };
    return sxml_arena_tree_add_leaf(sxml_arena_tree_from_state(state), &comment,
                                    &event->location);
}

static sxml_status sxml_arena_tree_add_processing_instruction(
    void *state, const sxml_processing_instruction_event *event) {
    sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    if (event->target.byte_count == 0 ||
        !sxml_arena_tree_accepts_content(arena_tree)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    /* The node name is the target, a name in no namespace (XDM 4.0,
       section 7.5.6). */
    sxml_name_identifier target_name = {.index = 0};
    sxml_status status = sxml_name_pool_intern_name(
        arena_tree->name_pool,
        &(sxml_name_request){.namespace_uri = sxml_well_known_namespace_identifier(
                                 SXML_NAMESPACE_NONE),
                             .local_name = event->target},
        &target_name);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_new_node instruction = {
        .node_kind = SXML_NODE_KIND_PROCESSING_INSTRUCTION,
        .node_name = target_name,
        .namespace_prefix = {.index = 0},
        .type_annotation = {.index = SXML_TYPE_NONE},
        .flags = 0,
        .content = event->data,
        .location = {.source_name = {.bytes = NULL, .byte_count = 0},
                     .line_number = 0,
                     .column_number = 0,
                     .byte_offset = 0},
    };
    return sxml_arena_tree_add_leaf(arena_tree, &instruction, &event->location);
}

static sxml_status sxml_arena_tree_add_unparsed_entity(
    void *state, const sxml_unparsed_entity *entity) {
    sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    /* Unparsed entities come from the DTD, before the document's content. */
    if (!sxml_arena_tree_open_node_is(arena_tree, SXML_NODE_KIND_DOCUMENT) ||
        arena_tree->node_count != 1 ||
        sxml_arena_tree_has_pending_text(arena_tree)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    void *memory = NULL;
    sxml_status status = sxml_arena_tree_allocate(
        arena_tree,
        (sxml_allocation_request){
            .byte_count = sizeof(sxml_arena_unparsed_entity),
            .alignment = alignof(sxml_arena_unparsed_entity)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_arena_unparsed_entity *copy = memory;
    status = sxml_arena_tree_copy_text(arena_tree, entity->entity_name,
                                       &copy->entity.entity_name);
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_copy_text(arena_tree, entity->system_identifier,
                                           &copy->entity.system_identifier);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_copy_text(arena_tree, entity->public_identifier,
                                           &copy->entity.public_identifier);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    copy->next_entity = arena_tree->newest_entity;
    arena_tree->newest_entity = copy;
    arena_tree->entity_count += 1;
    return SXML_STATUS_OK;
}

/* The open element's is-id and is-idrefs, which its typed value decides
   (XDM 4.0, 7.5.2.4; include/sxml/tree.h, D263). */
static sxml_status sxml_arena_tree_set_element_identity(
    void *state, const sxml_element_identity_event *event) {
    sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    if (!sxml_arena_tree_open_node_is(arena_tree, SXML_NODE_KIND_ELEMENT)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_arena_node *element = sxml_arena_tree_get_node(arena_tree, arena_tree->open_node);
    const uint16_t identity_flags =
        (uint16_t)(SXML_ARENA_NODE_IS_ID | SXML_ARENA_NODE_IS_IDREFS);
    element->flags = (uint16_t)((element->flags & ~identity_flags) |
                                sxml_arena_tree_flags_of((sxml_node_properties){
                                    .is_id = event->is_id,
                                    .is_idrefs = event->is_idrefs,
                                    .is_nilled = false}));
    return SXML_STATUS_OK;
}

static const sxml_tree_builder_operations sxml_arena_tree_builder_operations = {
    .start_document = sxml_arena_tree_start_document,
    .end_document = sxml_arena_tree_end_document,
    .start_element = sxml_arena_tree_start_element,
    .add_namespace_binding = sxml_arena_tree_add_namespace_binding,
    .add_attribute = sxml_arena_tree_add_attribute,
    .end_element = sxml_arena_tree_end_element,
    .add_text = sxml_arena_tree_add_text,
    .add_comment = sxml_arena_tree_add_comment,
    .add_processing_instruction = sxml_arena_tree_add_processing_instruction,
    .add_unparsed_entity = sxml_arena_tree_add_unparsed_entity,
    .set_element_identity = sxml_arena_tree_set_element_identity,
};

sxml_tree_builder sxml_arena_tree_as_tree_builder(sxml_arena_tree *arena_tree) {
    return (sxml_tree_builder){
        .state = arena_tree,
        .operations = &sxml_arena_tree_builder_operations,
    };
}

bool sxml_tree_builder_preserves_cdata(sxml_tree_builder builder) {
    return builder.operations == &sxml_arena_tree_builder_operations;
}

/* Reserve before adding the text, so failure cannot leave an unmarked
   section in the pending run. The tables live entirely in the tree arena. */
static sxml_status sxml_arena_tree_reserve_cdata(sxml_arena_tree *arena_tree) {
    if (arena_tree->cdata == NULL) {
        void *memory = NULL;
        const sxml_status status = sxml_arena_tree_allocate(arena_tree,
            (sxml_allocation_request){.byte_count = sizeof(sxml_arena_cdata),
                                      .alignment = alignof(sxml_arena_cdata)}, &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        arena_tree->cdata = memory;
        *arena_tree->cdata = (sxml_arena_cdata){0};
    }
    sxml_arena_cdata *cdata = arena_tree->cdata;
    const sxml_allocator allocator = sxml_arena_as_allocator(arena_tree->arena);
    void *sections = cdata->sections;
    sxml_status status = sxml_allocator_reserve_array(allocator,
        &(sxml_array_reservation_request){.elements = &sections, .capacity = &cdata->section_capacity,
            .element_count = cdata->section_count, .required_count = cdata->section_count + 1,
            .element_size = sizeof(sxml_cdata_section), .element_alignment = alignof(sxml_cdata_section)});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    cdata->sections = sections;
    void *runs = cdata->runs;
    status = sxml_allocator_reserve_array(allocator,
        &(sxml_array_reservation_request){.elements = &runs, .capacity = &cdata->run_capacity,
            .element_count = cdata->run_count, .required_count = cdata->run_count + 1,
            .element_size = sizeof(sxml_arena_cdata_run), .element_alignment = alignof(sxml_arena_cdata_run)});
    if (status == SXML_STATUS_OK) {
        cdata->runs = runs;
    }
    return status;
}

sxml_status sxml_tree_builder_add_cdata_section(sxml_tree_builder builder, const sxml_text_event *event) {
    if (!sxml_tree_builder_preserves_cdata(builder)) {
        return event->text.byte_count == 0 ? SXML_STATUS_OK : builder.operations->add_text(builder.state, event);
    }
    sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(builder.state);
    sxml_status status = sxml_arena_tree_reserve_cdata(arena_tree);
    if (status == SXML_STATUS_OK) {
        status = sxml_arena_tree_add_text(builder.state, event);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }

    sxml_arena_cdata *cdata = arena_tree->cdata;
    /* The reservation above left room for one more run. */
    if (cdata->runs == NULL) {
        return SXML_STATUS_OUT_OF_MEMORY;
    }
    const uint32_t parent = arena_tree->has_open_node ? arena_tree->open_node : UINT32_MAX;
    sxml_arena_cdata_run *run = cdata->run_count == 0 ? NULL : &cdata->runs[cdata->run_count - 1];
    if (run == NULL || run->node_number != arena_tree->node_count || run->parent != parent) {
        run = &cdata->runs[cdata->run_count++];
        *run = (sxml_arena_cdata_run){.node_number = arena_tree->node_count, .parent = parent,
                                      .first_section = cdata->section_count};
    }
    const size_t pending = arena_tree->text_used_byte_count - arena_tree->pending_text_offset;
    cdata->sections[cdata->section_count++] =
        (sxml_cdata_section){.offset = pending - event->text.byte_count, .length = event->text.byte_count};
    run->count++;
    return SXML_STATUS_OK;
}

static const sxml_arena_tree *sxml_arena_tree_with_cdata(sxml_node_reference node) {
    if (node.tree == NULL || !node.tree->is_completed_arena || node.namespace_number != 0 ||
        node.node_index.index >= node.tree->node_count) {
        return NULL;
    }
    const sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(node.tree->state);
    return arena_tree->cdata == NULL ? NULL : arena_tree;
}

/* Runs are appended in preorder. With the same node number, the builder
   can only close ancestors, so parent numbers decrease. */
static size_t sxml_arena_tree_lower_bound_cdata(const sxml_arena_cdata *cdata,
                                                uint32_t node_number, uint32_t parent) {
    size_t first = 0;
    size_t end = cdata->run_count;
    while (first < end) {
        const size_t middle = first + (end - first) / 2;
        const sxml_arena_cdata_run *run = &cdata->runs[middle];
        if (run->node_number < node_number || (run->node_number == node_number && run->parent > parent)) {
            first = middle + 1;
        } else {
            end = middle;
        }
    }
    return first;
}

static sxml_cdata_section_view sxml_arena_tree_find_cdata(const sxml_arena_cdata *cdata,
                                                          uint32_t node_number, uint32_t parent) {
    const size_t index = sxml_arena_tree_lower_bound_cdata(cdata, node_number, parent);
    if (index < cdata->run_count) {
        const sxml_arena_cdata_run *run = &cdata->runs[index];
        if (run->node_number == node_number && run->parent == parent) {
            return (sxml_cdata_section_view){.sections = &cdata->sections[run->first_section], .count = run->count};
        }
    }
    return (sxml_cdata_section_view){0};
}

sxml_status sxml_node_get_cdata_sections(sxml_node_reference node, sxml_cdata_section_view *result) {
    *result = (sxml_cdata_section_view){0};
    const sxml_arena_tree *arena_tree = sxml_arena_tree_with_cdata(node);
    if (arena_tree != NULL) {
        const sxml_arena_node *stored = sxml_arena_tree_get_node(arena_tree, node.node_index.index);
        if (stored->node_kind == SXML_NODE_KIND_TEXT) {
            const uint32_t parent = (stored->flags & SXML_ARENA_NODE_HAS_PARENT) != 0 ? stored->parent : UINT32_MAX;
            *result = sxml_arena_tree_find_cdata(arena_tree->cdata, node.node_index.index, parent);
        }
    }
    return SXML_STATUS_OK;
}

size_t sxml_node_leading_empty_cdata_count(sxml_node_reference node) {
    const sxml_arena_tree *arena_tree = sxml_arena_tree_with_cdata(node);
    if (arena_tree == NULL) {
        return 0;
    }
    const sxml_arena_node *stored = sxml_arena_tree_get_node(arena_tree, node.node_index.index);
    if (stored->node_kind == SXML_NODE_KIND_TEXT || (stored->flags & SXML_ARENA_NODE_HAS_PARENT) == 0) {
        return 0;
    }
    return sxml_arena_tree_find_cdata(arena_tree->cdata, node.node_index.index, stored->parent).count;
}

size_t sxml_node_trailing_empty_cdata_count(sxml_node_reference parent) {
    const sxml_arena_tree *arena_tree = sxml_arena_tree_with_cdata(parent);
    if (arena_tree == NULL) {
        return 0;
    }
    const sxml_arena_node *stored = sxml_arena_tree_get_node(arena_tree, parent.node_index.index);
    return sxml_arena_tree_find_cdata(arena_tree->cdata, stored->last_descendant + 1, parent.node_index.index).count;
}

static bool sxml_arena_tree_has_only_xml_binding(const sxml_arena_node *node) {
    return node->namespace_bindings.namespace_binding_count == 1 &&
           node->namespace_bindings.namespace_bindings[0].namespace_uri.index == SXML_NAMESPACE_XML;
}

/* Whether a child scope may leave out a prefix its parent binds. */
typedef enum sxml_arena_undeclarations {
    SXML_ARENA_UNDECLARATIONS_REFUSED,
    SXML_ARENA_UNDECLARATIONS_PERMITTED,
} sxml_arena_undeclarations;

/* The event builder emits inherited prefixes first, then new declarations.
   When copied under a new parent, every extra prefix would be inherited. */
static bool sxml_arena_tree_scope_replays(sxml_namespace_binding_view parent,
                                          sxml_namespace_binding_view child,
                                          sxml_arena_undeclarations undeclarations) {
    if (parent.namespace_bindings == child.namespace_bindings ||
        parent.namespace_binding_count == 1) {
        return true;
    }
    size_t index = 0;
    for (size_t parent_index = 0; parent_index < parent.namespace_binding_count; ++parent_index) {
        const sxml_namespace_prefix_identifier prefix = parent.namespace_bindings[parent_index].namespace_prefix;
        if (!sxml_binding_view_find_prefix(child, prefix).is_found) {
            if (undeclarations == SXML_ARENA_UNDECLARATIONS_PERMITTED) {
                continue;
            }
            return false;
        }
        if (child.namespace_bindings[index++].namespace_prefix.index != prefix.index) {
            return false;
        }
    }
    return true;
}

typedef struct sxml_arena_element_span {
    const sxml_arena_tree *tree;
    uint32_t first;
    uint32_t last;
} sxml_arena_element_span;

static bool sxml_arena_tree_can_relocate(sxml_arena_element_span span, const sxml_copy_request *request) {
    const bool strips_identity = request->strips_identity && !request->preserves_type_annotations;
    if (!span.tree->has_extended_namespace_bindings && !strips_identity) {
        return true;
    }
    for (uint32_t number = span.first; number <= span.last; ++number) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(span.tree, number);
        if (node->node_kind == SXML_NODE_KIND_ELEMENT && !sxml_arena_tree_has_only_xml_binding(node)) {
            if (!request->preserves_namespaces) {
                return false;
            }
            if (number != span.first) {
                const sxml_arena_node *parent = sxml_arena_tree_get_node(span.tree, node->parent);
                if (!sxml_arena_tree_scope_replays(parent->namespace_bindings, node->namespace_bindings,
                                                   SXML_ARENA_UNDECLARATIONS_PERMITTED)) {
                    return false;
                }
            }
        }
        if (strips_identity && node->node_kind == SXML_NODE_KIND_ATTRIBUTE &&
            (node->flags & SXML_ARENA_NODE_IS_ID) != 0) {
            /* The event path distinguishes xml:id from other ID attributes. */
            return false;
        }
    }
    return true;
}

static sxml_status sxml_arena_tree_relocate_scope(sxml_arena_tree *target, sxml_arena_node *node,
                                                 const sxml_arena_node *source_parent) {
    const sxml_namespace_binding_view bindings = node->namespace_bindings;
    if (source_parent != NULL) {
        if (source_parent->namespace_bindings.namespace_bindings == bindings.namespace_bindings) {
            node->namespace_bindings = sxml_arena_tree_get_node(target, node->parent)->namespace_bindings;
            return SXML_STATUS_OK;
        }
    } else if (sxml_arena_tree_open_node_is(target, SXML_NODE_KIND_ELEMENT)) {
        const sxml_namespace_binding_view parent = sxml_arena_tree_get_node(target, target->open_node)->namespace_bindings;
        if (parent.namespace_binding_count == bindings.namespace_binding_count &&
            memcmp(parent.namespace_bindings, bindings.namespace_bindings,
                   bindings.namespace_binding_count * sizeof(sxml_namespace_binding)) == 0) {
            node->namespace_bindings = parent;
            return SXML_STATUS_OK;
        }
    }
    void *memory = NULL;
    const sxml_status status = sxml_arena_tree_allocate_array(target,
        (sxml_array_request){.element_count = bindings.namespace_binding_count,
                             .element_byte_count = sizeof(sxml_namespace_binding),
                             .alignment = alignof(sxml_namespace_binding)}, &memory);
    if (status == SXML_STATUS_OK) {
        memcpy(memory, bindings.namespace_bindings, bindings.namespace_binding_count * sizeof(sxml_namespace_binding));
        node->namespace_bindings.namespace_bindings = memory;
    }
    return status;
}

static sxml_status sxml_arena_tree_relocate_nodes(sxml_arena_tree *target, sxml_arena_element_span span,
                                                 const sxml_copy_request *request) {
    const uint32_t destination = target->node_count;
    const uint32_t offset = destination - span.first;
    const bool strips_identity = request->strips_identity && !request->preserves_type_annotations;
    for (uint32_t number = span.first; number <= span.last; ++number) {
        sxml_status status = sxml_arena_tree_reserve_node(target);
        if (status != SXML_STATUS_OK) {
            target->node_count = destination;
            return status;
        }
        sxml_arena_node *node = sxml_arena_tree_get_node(target, target->node_count);
        const sxml_arena_node *original = sxml_arena_tree_get_node(span.tree, number);
        *node = *original;
        node->last_descendant += offset;
        if ((node->flags & SXML_ARENA_NODE_HAS_CHILD) != 0) {
            node->last_child += offset;
        }
        if (number == span.first) {
            node->parent = node->previous_sibling = node->next_sibling = 0;
            node->flags = (uint16_t)(node->flags & ~(SXML_ARENA_NODE_HAS_PARENT |
                SXML_ARENA_NODE_HAS_PREVIOUS_SIBLING | SXML_ARENA_NODE_HAS_NEXT_SIBLING));
        } else {
            node->parent += offset;
            if ((node->flags & SXML_ARENA_NODE_HAS_PREVIOUS_SIBLING) != 0) {
                node->previous_sibling += offset;
            }
            if ((node->flags & SXML_ARENA_NODE_HAS_NEXT_SIBLING) != 0) {
                node->next_sibling += offset;
            }
        }
        if (node->node_kind == SXML_NODE_KIND_ELEMENT) {
            if (node->namespace_bindings.namespace_binding_count == 1) {
                node->namespace_bindings = target->base_bindings;
            } else {
                const sxml_arena_node *source_parent = number == span.first ? NULL
                    : sxml_arena_tree_get_node(span.tree, original->parent);
                status = sxml_arena_tree_relocate_scope(target, node, source_parent);
            }
            if (!request->preserves_type_annotations) {
                node->type_annotation.index = SXML_TYPE_XS_UNTYPED;
                node->flags = (uint16_t)(node->flags & ~SXML_ARENA_NODE_IS_NILLED);
            }
        } else {
            status = sxml_arena_tree_copy_text(target, node->content, &node->content);
            if (node->node_kind == SXML_NODE_KIND_ATTRIBUTE && !request->preserves_type_annotations) {
                node->type_annotation.index = SXML_TYPE_XS_UNTYPED_ATOMIC;
            }
        }
        if (strips_identity) {
            node->flags = (uint16_t)(node->flags & ~(SXML_ARENA_NODE_IS_ID | SXML_ARENA_NODE_IS_IDREFS));
        }
        if (status != SXML_STATUS_OK) {
            target->node_count = destination;
            return status;
        }
        target->node_count += 1;
    }
    if (target->has_open_node) {
        sxml_arena_tree_link_child(target, sxml_arena_tree_get_node(target, destination), destination);
    } else {
        target->phase = SXML_ARENA_TREE_PHASE_COMPLETE;
    }
    target->has_extended_namespace_bindings |= span.tree->has_extended_namespace_bindings;
    return SXML_STATUS_OK;
}

sxml_status sxml_arena_tree_try_copy_element(sxml_tree_builder builder,
    const sxml_copy_request *request, sxml_arena_copy_outcome *outcome) {
    *outcome = SXML_ARENA_COPY_DECLINED;
    const sxml_node_reference origin = request->node;
    if (builder.operations != &sxml_arena_tree_builder_operations || !origin.tree->is_completed_arena ||
        origin.namespace_number != 0 || origin.node_index.index >= origin.tree->node_count) {
        return SXML_STATUS_OK;
    }
    sxml_arena_tree *target = sxml_arena_tree_from_state(builder.state);
    const sxml_arena_tree *source = sxml_arena_tree_from_state(origin.tree->state);
    if (source->name_pool != target->name_pool || !sxml_arena_tree_accepts_content(target) ||
        target->configuration.keeps_locations || target->configuration.maximum_depth != 0 ||
        target->configuration.maximum_node_count != 0 || target->configuration.maximum_text_byte_count != 0) {
        return SXML_STATUS_OK;
    }
    const uint32_t first = origin.node_index.index;
    const sxml_arena_node *root = sxml_arena_tree_get_node(source, first);
    const sxml_arena_element_span span = {.tree = source, .first = first, .last = root->last_descendant};
    if (root->node_kind != SXML_NODE_KIND_ELEMENT || !sxml_arena_tree_can_relocate(span, request)) {
        return SXML_STATUS_OK;
    }
    if (source->cdata != NULL) {
        /* Use the event copy for an annotated subtree. At its final gap
           only the root or one of its descendants can own its sections. */
        const size_t index = sxml_arena_tree_lower_bound_cdata(source->cdata, first + 1, UINT32_MAX);
        if (index < source->cdata->run_count) {
            const sxml_arena_cdata_run *run = &source->cdata->runs[index];
            if (run->node_number <= span.last ||
                (run->node_number == span.last + 1 && run->parent >= first)) {
                return SXML_STATUS_OK;
            }
        }
    }
    sxml_status status = sxml_arena_tree_prepare_content(target);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (request->inherits_namespaces && sxml_arena_tree_open_node_is(target, SXML_NODE_KIND_ELEMENT) &&
        !sxml_arena_tree_scope_replays(sxml_arena_tree_get_node(target, target->open_node)->namespace_bindings,
                                      root->namespace_bindings, SXML_ARENA_UNDECLARATIONS_REFUSED)) {
        return SXML_STATUS_OK;
    }
    if ((uint64_t)target->node_count + root->last_descendant - first + 1 >= UINT32_MAX) {
        return SXML_STATUS_LIMIT_EXCEEDED;
    }
    sxml_namespace_binding_view bindings;
    status = sxml_arena_tree_get_base_bindings(target, &bindings);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *outcome = SXML_ARENA_COPY_DONE;
    return sxml_arena_tree_relocate_nodes(target, span, request);
}

uint64_t sxml_arena_prove_equal_xml_content(sxml_node_pair pair, uint64_t maximum_nodes) {
    const sxml_node_reference first = pair.first;
    const sxml_node_reference second = pair.second;
    if (first.tree == NULL || second.tree == NULL ||
        !first.tree->is_completed_arena || !second.tree->is_completed_arena ||
        first.namespace_number != 0 || second.namespace_number != 0 ||
        first.tree->name_pool != second.tree->name_pool ||
        first.node_index.index >= first.tree->node_count || second.node_index.index >= second.tree->node_count) {
        return 0;
    }
    const sxml_arena_tree *left = sxml_arena_tree_from_state(first.tree->state);
    const sxml_arena_tree *right = sxml_arena_tree_from_state(second.tree->state);
    const uint32_t first_start = first.node_index.index;
    const uint32_t second_start = second.node_index.index;
    const sxml_arena_node *first_root = sxml_arena_tree_get_node(left, first_start);
    const sxml_arena_node *second_root = sxml_arena_tree_get_node(right, second_start);
    const uint32_t count = first_root->last_descendant - first_start + 1;
    if ((first_root->node_kind != SXML_NODE_KIND_ELEMENT && first_root->node_kind != SXML_NODE_KIND_DOCUMENT) ||
        first_root->node_kind != second_root->node_kind || count < 8 || count > maximum_nodes ||
        second_root->last_descendant - second_start + 1 != count) {
        return 0;
    }
    for (uint32_t offset = 0; offset < count; ++offset) {
        const sxml_arena_node *first_node = sxml_arena_tree_get_node(left, first_start + offset);
        const sxml_arena_node *second_node = sxml_arena_tree_get_node(right, second_start + offset);
        if (first_node->node_kind != second_node->node_kind || first_node->node_name.index != second_node->node_name.index ||
            (offset != 0 && first_node->parent - first_start != second_node->parent - second_start)) {
            return 0;
        }
        if (first_node->node_kind == SXML_NODE_KIND_ELEMENT || first_node->node_kind == SXML_NODE_KIND_DOCUMENT) {
            if (first_node->attribute_count != second_node->attribute_count || first_node->type_annotation.index != second_node->type_annotation.index ||
                (first_node->node_kind == SXML_NODE_KIND_ELEMENT && first_node->type_annotation.index != SXML_TYPE_XS_UNTYPED &&
                 first_node->type_annotation.index != SXML_TYPE_XS_ANY_TYPE)) {
                return 0;
            }
        } else if ((first_node->node_kind == SXML_NODE_KIND_ATTRIBUTE &&
                    (first_node->type_annotation.index != SXML_TYPE_XS_UNTYPED_ATOMIC ||
                     second_node->type_annotation.index != SXML_TYPE_XS_UNTYPED_ATOMIC)) ||
                   !sxml_byte_view_equals(first_node->content, second_node->content)) {
            return 0;
        }
    }
    return count;
}

/* ----------------------------------------------------- Tree operations */

static sxml_status sxml_arena_tree_describe_tree(
    void *state, sxml_tree_description *description) {
    const sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    *description = (sxml_tree_description){
        .node_count = arena_tree->node_count,
        .document_uri = arena_tree->document_uri,
        .base_uri = arena_tree->base_uri,
        .name_pool = arena_tree->name_pool,
    };
    return SXML_STATUS_OK;
}

static bool sxml_arena_node_has_flag(const sxml_arena_node *node,
                                     unsigned flag) {
    return (node->flags & flag) != 0;
}

void sxml_arena_named_axis_start(sxml_node_reference origin, sxml_named_axis_step step,
                                 sxml_named_axis_cursor *cursor) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(origin.tree->state);
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, origin.node_index.index);
    const bool attribute = step.axis == SXML_AXIS_ATTRIBUTE;
    *cursor = (sxml_named_axis_cursor){
        .tree = origin.tree, .name = step.name, .next = UINT32_MAX,
        .attributes_left = attribute ? node->attribute_count : 0, .is_attribute = attribute};
    if (attribute && cursor->attributes_left != 0) {
        cursor->next = origin.node_index.index + 1;
    } else if (!attribute && sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_CHILD)) {
        cursor->next = origin.node_index.index + 1 + node->attribute_count;
    }
}

static inline bool advance_named_axis(sxml_named_axis_cursor *cursor, sxml_node_reference *node,
                                       uint64_t *examined) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(cursor->tree->state);
    while (cursor->next != UINT32_MAX) {
        const uint32_t number = cursor->next;
        const sxml_arena_node *stored = sxml_arena_tree_get_node(arena, number);
        if (examined != NULL) {
            *examined += 1;
        }
        if (cursor->is_attribute) {
            cursor->attributes_left -= 1;
            cursor->next = cursor->attributes_left != 0 ? number + 1 : UINT32_MAX;
        } else {
            cursor->next = sxml_arena_node_has_flag(stored, SXML_ARENA_NODE_HAS_NEXT_SIBLING)
                               ? stored->next_sibling : UINT32_MAX;
        }
        if ((cursor->name.index == 0 || stored->node_name.index == cursor->name.index) &&
            stored->node_kind == (cursor->is_attribute ? SXML_NODE_KIND_ATTRIBUTE : SXML_NODE_KIND_ELEMENT)) {
            *node = sxml_node_reference_of_stored_node(
                (sxml_stored_node_request){.tree = cursor->tree, .node_number = number});
            return true;
        }
    }
    return false;
}

bool sxml_arena_named_axis_next(sxml_named_axis_cursor *cursor, sxml_node_reference *node) {
    return advance_named_axis(cursor, node, NULL);
}

bool sxml_arena_named_axis_next_counted(sxml_named_axis_cursor *cursor, sxml_node_reference *node,
                                        uint64_t *examined) {
    return advance_named_axis(cursor, node, examined);
}

sxml_named_descendant_cursor sxml_arena_named_descendants_start(
    sxml_node_reference origin, sxml_named_axis_step step) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(origin.tree->state);
    const uint32_t first = origin.node_index.index;
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, first);
    return (sxml_named_descendant_cursor){
        .tree = origin.tree, .name = step.name, .last = node->last_descendant,
        .next = step.axis == SXML_AXIS_DESCENDANT_OR_SELF ? first : first + 1 + node->attribute_count};
}

bool sxml_arena_named_descendants_next(sxml_named_descendant_cursor *cursor, uint32_t *number) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(cursor->tree->state);
    while (cursor->next <= cursor->last) {
        const uint32_t current = cursor->next;
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, current);
        cursor->next = current + 1 + node->attribute_count;
        if (node->node_kind == SXML_NODE_KIND_ELEMENT &&
            (cursor->name.index == 0 || node->node_name.index == cursor->name.index)) {
            *number = current;
            return true;
        }
    }
    return false;
}

/* The offsets partition a single array of preorder numbers by expanded
   name. Each partition can be narrowed to any subtree by binary search. */
typedef struct sxml_arena_element_names {
    uint64_t examined;
    uint32_t first_name;
    uint32_t name_count;
    uint32_t offsets[];
} sxml_arena_element_names;

/* Endpoints are emitted by closing the preceding subtrees before opening
   the next node. The parent links serve as the stack of open elements. */
static void index_element_endpoints(const sxml_arena_tree *arena, sxml_arena_element_names *index,
                                    uint32_t *ends) {
    uint32_t open = UINT32_MAX;
    for (uint32_t number = 0;;) {
        while (open != UINT32_MAX) {
            const sxml_arena_node *node = sxml_arena_tree_get_node(arena, open);
            if (node->last_descendant >= number) {
                break;
            }
            ends[index->offsets[node->node_name.index - index->first_name]++] = node->last_descendant;
            open = UINT32_MAX;
            if (sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_PARENT) &&
                sxml_arena_tree_get_node(arena, node->parent)->node_kind == SXML_NODE_KIND_ELEMENT) {
                open = node->parent;
            }
        }
        if (number == arena->node_count) {
            break;
        }
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
        if (node->node_kind == SXML_NODE_KIND_ELEMENT) {
            open = number;
        }
        number += 1 + node->attribute_count;
    }
    for (uint32_t name_offset = index->name_count; name_offset > 0; --name_offset) {
        index->offsets[name_offset] = index->offsets[name_offset - 1];
    }
    index->offsets[0] = 0;
}

/* What an element name index holds for each name. */
typedef enum sxml_element_name_layout {
    /* The element numbers, in document order. */
    SXML_ELEMENT_NAMES_STARTS,
    /* Also the last descendant of each, for ancestor counts. */
    SXML_ELEMENT_NAMES_STARTS_AND_ENDS,
} sxml_element_name_layout;

static sxml_arena_element_names *build_element_names(sxml_tree *tree, sxml_element_name_layout layout) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    uint32_t first_name = UINT32_MAX;
    uint32_t last_name = 0;
    uint32_t element_count = 0;
    for (uint32_t number = 0; number < arena->node_count;) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
        if (node->node_kind == SXML_NODE_KIND_ELEMENT) {
            const uint32_t name_offset = node->node_name.index;
            first_name = name_offset < first_name ? name_offset : first_name;
            last_name = name_offset > last_name ? name_offset : last_name;
            element_count += 1;
        }
        number += 1 + node->attribute_count;
    }
    if (element_count == 0 || last_name - first_name >= arena->node_count + 4096) {
        return NULL;
    }
    const uint32_t name_count = last_name - first_name + 1;
    const size_t offset_bytes = ((size_t)name_count + 1) * sizeof(uint32_t);
    void *memory = NULL;
    if (sxml_allocator_allocate(tree->optimization_allocator,
                                (sxml_allocation_request){
                                    .byte_count = sizeof(sxml_arena_element_names) + offset_bytes +
                                                  (size_t)element_count * sizeof(uint32_t) * (layout == SXML_ELEMENT_NAMES_STARTS_AND_ENDS ? 2 : 1),
                                    .alignment = alignof(sxml_arena_element_names)},
                                &memory) != SXML_STATUS_OK) {
        return NULL;
    }
    sxml_arena_element_names *index = memory;
    *index = (sxml_arena_element_names){.first_name = first_name, .name_count = name_count};
    memset(index->offsets, 0, offset_bytes);
    for (uint32_t number = 0; number < arena->node_count;) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
        if (node->node_kind == SXML_NODE_KIND_ELEMENT) {
            index->offsets[node->node_name.index - first_name] += 1;
        }
        number += 1 + node->attribute_count;
    }
    uint32_t end = 0;
    for (uint32_t name_offset = 0; name_offset < name_count; name_offset += 1) {
        end += index->offsets[name_offset];
        index->offsets[name_offset] = end;
    }
    index->offsets[name_count] = end;
    uint32_t *numbers = index->offsets + name_count + 1;
    for (uint32_t number = arena->node_count; number != 0;) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, --number);
        if (node->node_kind == SXML_NODE_KIND_ELEMENT) {
            numbers[--index->offsets[node->node_name.index - first_name]] = number;
        }
    }
    if (layout == SXML_ELEMENT_NAMES_STARTS_AND_ENDS) {
        index_element_endpoints(arena, index, numbers + element_count);
    }
    return index;
}

static sxml_arena_element_names *ensure_element_name_index(sxml_tree *tree,
                                                            sxml_tree_optimization_slot slot) {
    sxml_arena_element_names *index = tree->optimizations[slot];
    if (index == NULL) {
        void *memory = NULL;
        if (sxml_allocator_allocate(tree->optimization_allocator,
                                    (sxml_allocation_request){
                                        .byte_count = sizeof(sxml_arena_element_names),
                                        .alignment = alignof(sxml_arena_element_names)},
                                    &memory) != SXML_STATUS_OK) {
            return NULL;
        }
        index = memory;
        *index = (sxml_arena_element_names){0};
        tree->optimizations[slot] = index;
    }
    return index;
}

void sxml_arena_record_descendant_scan(sxml_tree *tree, uint32_t examined) {
    if (examined < 128 || tree->node_count > 1000000) {
        return;
    }
    sxml_arena_element_names *index = ensure_element_name_index(tree, SXML_TREE_OPTIMIZATION_ELEMENT_NAMES);
    if (index != NULL && index->name_count == 0 && index->examined != UINT64_MAX) {
        index->examined += examined;
    }
}

static size_t lower_node_number(const uint32_t *numbers, size_t count, uint32_t target) {
    size_t first = 0;
    while (first < count) {
        const size_t middle = first + (count - first) / 2;
        if (numbers[middle] < target) {
            first = middle + 1;
        } else {
            count = middle;
        }
    }
    return first;
}

bool sxml_arena_find_named_descendants(sxml_named_descendant_cursor cursor,
                                      sxml_node_number_view *matches) {
    sxml_tree *tree = cursor.tree;
    sxml_arena_element_names *index = tree->optimizations[SXML_TREE_OPTIMIZATION_ELEMENT_NAMES];
    if (cursor.next > cursor.last) {
        *matches = (sxml_node_number_view){0};
        return true;
    }
    if (index == NULL || cursor.name.index == 0) {
        return false;
    }
    if (index->name_count == 0) {
        if (index->examined < (uint64_t)tree->node_count * 2 || index->examined == UINT64_MAX) {
            return false;
        }
        sxml_arena_element_names *built = build_element_names(tree, SXML_ELEMENT_NAMES_STARTS);
        if (built == NULL) {
            index->examined = UINT64_MAX;
            return false;
        }
        sxml_allocator_release(tree->optimization_allocator, index);
        index = built;
        tree->optimizations[SXML_TREE_OPTIMIZATION_ELEMENT_NAMES] = index;
    }
    const uint32_t name = cursor.name.index - index->first_name;
    if (name >= index->name_count) {
        *matches = (sxml_node_number_view){0};
        return true;
    }
    const uint32_t *numbers = index->offsets + index->name_count + 1 + index->offsets[name];
    const size_t count = index->offsets[name + 1] - index->offsets[name];
    const size_t first = lower_node_number(numbers, count, cursor.next);
    const size_t end = first + lower_node_number(numbers + first, count - first, cursor.last + 1);
    *matches = (sxml_node_number_view){.numbers = numbers + first, .count = end - first};
    return true;
}

static bool read_named_ancestor_count(sxml_axis_count_request request,
                                       uint32_t *count, uint64_t *examined) {
    sxml_tree *tree = request.origin.tree;
    const uint32_t number = request.origin.node_index.index;
    const sxml_tree_optimization_slot slot = SXML_TREE_OPTIMIZATION_ANCESTOR_NAMES;
    sxml_arena_element_names *index = tree->optimizations[slot];
    *examined = 0;
    if (index != NULL && index->name_count == 0 && index->examined != UINT64_MAX &&
        index->examined >= (uint64_t)tree->node_count * 4) {
        *examined = (uint64_t)tree->node_count * 6;
        sxml_arena_element_names *built = build_element_names(tree, SXML_ELEMENT_NAMES_STARTS_AND_ENDS);
        if (built == NULL) {
            index->examined = UINT64_MAX;
        } else {
            sxml_allocator_release(tree->optimization_allocator, index);
            tree->optimizations[slot] = built;
            index = built;
        }
    }
    if (index != NULL && index->name_count != 0) {
        const uint32_t key = request.name.index - index->first_name;
        if (key >= index->name_count) {
            *count = 0;
            return true;
        }
        const uint32_t *starts = index->offsets + index->name_count + 1 + index->offsets[key];
        const uint32_t *ends = starts + index->offsets[index->name_count];
        const size_t length = index->offsets[key + 1] - index->offsets[key];
        /* A matching ancestor has opened at this position and has yet to
           close. Strictly earlier starts exclude the origin itself. */
        *examined += 64;
        *count = (uint32_t)(lower_node_number(starts, length, number + (request.includes_self ? 1 : 0)) -
                            lower_node_number(ends, length, number));
        return true;
    }
    return false;
}

typedef struct sxml_arena_ancestor_depths {
    uint64_t examined;
    bool has_depths;
    uint32_t depths[];
} sxml_arena_ancestor_depths;

/* In a completed XML arena, a parent always precedes its children and
   attributes. Store the element depth and one bit for a document parent. */
#define SXML_ANCESTOR_DOCUMENT_BIT UINT32_C(0x80000000)

static sxml_arena_ancestor_depths *build_ancestor_depths(sxml_tree *tree) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    void *memory = NULL;
    if (sxml_allocator_allocate(tree->optimization_allocator,
            (sxml_allocation_request){.byte_count = sizeof(sxml_arena_ancestor_depths) +
                (size_t)tree->node_count * sizeof(uint32_t), .alignment = alignof(sxml_arena_ancestor_depths)},
            &memory) != SXML_STATUS_OK) {
        return NULL;
    }
    sxml_arena_ancestor_depths *index = memory;
    *index = (sxml_arena_ancestor_depths){.has_depths = true};
    for (uint32_t number = 0; number < tree->node_count; ++number) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
        uint32_t depth = 0;
        if (sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_PARENT)) {
            const sxml_arena_node *parent = sxml_arena_tree_get_node(arena, node->parent);
            depth = index->depths[node->parent];
            depth += parent->node_kind == SXML_NODE_KIND_ELEMENT;
            if (parent->node_kind == SXML_NODE_KIND_DOCUMENT) {
                depth |= SXML_ANCESTOR_DOCUMENT_BIT;
            }
        }
        index->depths[number] = depth;
    }
    return index;
}

static bool read_ancestor_depth(sxml_axis_count_request request,
                                 uint32_t *count, uint64_t *examined) {
    sxml_tree *tree = request.origin.tree;
    sxml_arena_ancestor_depths *index = tree->optimizations[SXML_TREE_OPTIMIZATION_ANCESTOR_DEPTHS];
    if (index == NULL) {
        return false;
    }
    if (!index->has_depths) {
        if (index->examined == UINT64_MAX || index->examined < (uint64_t)tree->node_count * 2) {
            return false;
        }
        *examined = (uint64_t)tree->node_count * 2;
        sxml_arena_ancestor_depths *built = build_ancestor_depths(tree);
        if (built == NULL) {
            index->examined = UINT64_MAX;
            return false;
        }
        sxml_allocator_release(tree->optimization_allocator, index);
        tree->optimizations[SXML_TREE_OPTIMIZATION_ANCESTOR_DEPTHS] = built;
        index = built;
    }
    const uint32_t number = request.origin.node_index.index;
    const uint32_t depth = index->depths[number];
    *count = depth & ~SXML_ANCESTOR_DOCUMENT_BIT;
    *count += request.matches_nodes && (depth & SXML_ANCESTOR_DOCUMENT_BIT) != 0;
    if (request.includes_self) {
        const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
        *count += request.matches_nodes || sxml_arena_tree_get_node(arena, number)->node_kind == SXML_NODE_KIND_ELEMENT;
    }
    return true;
}

static void record_named_ancestor_walk(sxml_tree *tree, uint32_t parents) {
    sxml_arena_element_names *index = ensure_element_name_index(tree, SXML_TREE_OPTIMIZATION_ANCESTOR_NAMES);
    if (index != NULL && index->examined != UINT64_MAX) {
        index->examined += parents;
    }
}

static void record_wildcard_ancestor_walk(sxml_tree *tree, uint32_t parents) {
    sxml_arena_ancestor_depths *index = tree->optimizations[SXML_TREE_OPTIMIZATION_ANCESTOR_DEPTHS];
    if (index == NULL) {
        void *memory = NULL;
        if (sxml_allocator_allocate(tree->optimization_allocator,
                (sxml_allocation_request){.byte_count = sizeof(*index), .alignment = alignof(sxml_arena_ancestor_depths)},
                &memory) != SXML_STATUS_OK) {
            return;
        }
        index = memory;
        *index = (sxml_arena_ancestor_depths){0};
        tree->optimizations[SXML_TREE_OPTIMIZATION_ANCESTOR_DEPTHS] = index;
    }
    if (index->examined != UINT64_MAX) {
        index->examined += parents;
    }
}

static bool matches_axis_count(const sxml_arena_node *node, sxml_axis_count_request request) {
    return request.matches_nodes || (node->node_kind == SXML_NODE_KIND_ELEMENT &&
        (request.name.index == 0 || request.name.index == node->node_name.index));
}

uint32_t sxml_arena_count_ancestors(sxml_axis_count_request request, uint64_t *examined) {
    sxml_tree *tree = request.origin.tree;
    const uint32_t number = request.origin.node_index.index;
    const bool wildcard = request.name.index == 0;
    *examined = 0;
    uint32_t count;
    if (wildcard ? read_ancestor_depth(request, &count, examined)
                 : read_named_ancestor_count(request, &count, examined)) {
        return count;
    }
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
    count = request.includes_self && matches_axis_count(node, request);
    uint32_t parents = 0;
    while (sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_PARENT)) {
        node = sxml_arena_tree_get_node(arena, node->parent);
        count += matches_axis_count(node, request);
        parents += 1;
    }
    if (parents >= 16 && tree->node_count >= 128 && tree->node_count <= 1000000) {
        if (wildcard) {
            record_wildcard_ancestor_walk(tree, parents);
        } else {
            record_named_ancestor_walk(tree, parents);
        }
    }
    *examined += parents;
    return count;
}

/* Per 64 preorder numbers, keep two bit masks and their prefix counts.
   A rank is one prefix count plus a population count in its last word. */
typedef struct sxml_descendant_rank_word {
    uint64_t element_bits;
    uint64_t content_bits;
    uint32_t preceding_elements;
    uint32_t preceding_content;
} sxml_descendant_rank_word;

typedef struct sxml_descendant_rank {
    uint64_t examined;
    bool is_ready;
    sxml_descendant_rank_word words[];
} sxml_descendant_rank;

static uint32_t population_count(uint64_t bits) {
#if defined(__GNUC__) || defined(__clang__)
    return (uint32_t)__builtin_popcountll(bits);
#else
    uint32_t count = 0;
    while (bits != 0) {
        bits &= bits - 1;
        ++count;
    }
    return count;
#endif
}

static bool is_descendant_content(const sxml_arena_node *node) {
    return node->node_kind != SXML_NODE_KIND_ATTRIBUTE && node->node_kind != SXML_NODE_KIND_NAMESPACE;
}

static sxml_descendant_rank *build_descendant_rank(sxml_tree *tree) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const size_t word_count = (size_t)tree->node_count / 64 + 1;
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate(tree->optimization_allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_descendant_rank) + word_count * sizeof(sxml_descendant_rank_word),
            .alignment = alignof(sxml_descendant_rank)}, &memory);
    if (status != SXML_STATUS_OK) {
        return NULL;
    }
    sxml_descendant_rank *rank = memory;
    *rank = (sxml_descendant_rank){.is_ready = true};
    uint32_t elements = 0;
    uint32_t content = 0;
    for (size_t word_index = 0; word_index < word_count; ++word_index) {
        sxml_descendant_rank_word word = {.preceding_elements = elements, .preceding_content = content};
        const uint32_t start = (uint32_t)word_index * 64;
        for (uint32_t bit_index = 0; bit_index < 64 && start + bit_index < tree->node_count; ++bit_index) {
            const sxml_arena_node *node = sxml_arena_tree_get_node(arena, start + bit_index);
            const bool is_element = node->node_kind == SXML_NODE_KIND_ELEMENT;
            const bool is_content = is_descendant_content(node);
            word.element_bits |= (uint64_t)is_element << bit_index;
            word.content_bits |= (uint64_t)is_content << bit_index;
            elements += is_element;
            content += is_content;
        }
        rank->words[word_index] = word;
    }
    return rank;
}

static uint32_t descendant_rank_before(const sxml_descendant_rank *rank, uint32_t end,
                                       const sxml_axis_count_request *request) {
    const sxml_descendant_rank_word *word = &rank->words[end / 64];
    const uint64_t mask = (UINT64_C(1) << (end % 64)) - 1;
    return request->matches_nodes ? word->preceding_content + population_count(word->content_bits & mask)
                                  : word->preceding_elements + population_count(word->element_bits & mask);
}

static const sxml_descendant_rank *read_descendant_rank(sxml_tree *tree, uint64_t *examined) {
    sxml_descendant_rank *rank = tree->optimizations[SXML_TREE_OPTIMIZATION_DESCENDANT_RANK];
    if (rank != NULL && !rank->is_ready && rank->examined != UINT64_MAX &&
        rank->examined >= (uint64_t)tree->node_count * 2) {
        sxml_descendant_rank *built = build_descendant_rank(tree);
        if (built == NULL) {
            rank->examined = UINT64_MAX;
        } else {
            *examined += tree->node_count;
            sxml_allocator_release(tree->optimization_allocator, rank);
            tree->optimizations[SXML_TREE_OPTIMIZATION_DESCENDANT_RANK] = built;
            rank = built;
        }
    }
    return rank != NULL && rank->is_ready ? rank : NULL;
}

static void record_descendant_rank_scan(sxml_tree *tree, uint32_t examined) {
    if (examined < 16 || tree->node_count < 128 || tree->node_count > 1000000) {
        return;
    }
    sxml_descendant_rank *rank = tree->optimizations[SXML_TREE_OPTIMIZATION_DESCENDANT_RANK];
    if (rank == NULL) {
        void *memory = NULL;
        if (sxml_allocator_allocate(tree->optimization_allocator,
            (sxml_allocation_request){.byte_count = sizeof(*rank), .alignment = alignof(sxml_descendant_rank)},
            &memory) != SXML_STATUS_OK) {
            return;
        }
        rank = memory;
        *rank = (sxml_descendant_rank){0};
        tree->optimizations[SXML_TREE_OPTIMIZATION_DESCENDANT_RANK] = rank;
    }
    if (!rank->is_ready && rank->examined != UINT64_MAX) {
        rank->examined += examined;
    }
}

typedef struct sxml_arena_count_interval {
    uint32_t first;
    uint32_t end;
} sxml_arena_count_interval;

static uint32_t count_axis_interval(sxml_axis_count_request request, sxml_arena_count_interval interval,
                                    uint64_t *examined) {
    sxml_tree *tree = request.origin.tree;
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const uint32_t first = interval.first;
    const uint32_t end = interval.end;
    uint32_t count = 0;
    *examined = 0;
    if (first >= end) {
        return 0;
    }
    if (request.name.index != 0) {
        sxml_named_descendant_cursor cursor = {.tree = tree, .name = request.name, .next = first, .last = end - 1};
        const sxml_arena_element_names *index = tree->optimizations[SXML_TREE_OPTIMIZATION_ELEMENT_NAMES];
        const bool has_index = index != NULL && index->name_count != 0;
        sxml_node_number_view matches;
        if (sxml_arena_find_named_descendants(cursor, &matches)) {
            *examined = 64 + (has_index ? 0 : (uint64_t)tree->node_count * 2);
            return (uint32_t)matches.count;
        }
        uint32_t matched_number;
        while (sxml_arena_named_descendants_next(&cursor, &matched_number)) {
            count += 1;
        }
        *examined = end - first;
        sxml_arena_record_descendant_scan(tree, end - first);
        return count;
    }
    const sxml_descendant_rank *rank = read_descendant_rank(tree, examined);
    if (rank != NULL) {
        return descendant_rank_before(rank, end, &request) -
               descendant_rank_before(rank, first, &request);
    }
    for (uint32_t index = first; index < end; ++index) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, index);
        count += request.matches_nodes ? is_descendant_content(node) : node->node_kind == SXML_NODE_KIND_ELEMENT;
    }
    *examined += end - first;
    record_descendant_rank_scan(tree, end - first);
    return count;
}

uint32_t sxml_arena_count_descendants(sxml_axis_count_request request, uint64_t *examined) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(request.origin.tree->state);
    const uint32_t number = request.origin.node_index.index;
    const sxml_arena_node *root = sxml_arena_tree_get_node(arena, number);
    const uint32_t self = request.includes_self && matches_axis_count(root, request);
    return self + count_axis_interval(request,
        (sxml_arena_count_interval){.first = number + 1 + root->attribute_count,
                                    .end = root->last_descendant + 1}, examined);
}

static uint32_t following_axis_start(const sxml_arena_tree *arena, const sxml_arena_node *node) {
    if (node->node_kind == SXML_NODE_KIND_ATTRIBUTE) {
        return node->parent + 1 + sxml_arena_tree_get_node(arena, node->parent)->attribute_count;
    }
    return node->last_descendant + 1;
}

uint32_t sxml_arena_count_document_order_axis(sxml_axis_count_request request, sxml_axis axis,
                                             uint64_t *examined) {
    sxml_tree *tree = request.origin.tree;
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const uint32_t number = request.origin.node_index.index;
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
    const uint32_t self = request.includes_self && matches_axis_count(node, request);
    const bool is_attribute = node->node_kind == SXML_NODE_KIND_ATTRIBUTE;
    const uint32_t reference = is_attribute ? node->parent : number;
    if (axis == SXML_AXIS_FOLLOWING || axis == SXML_AXIS_FOLLOWING_OR_SELF) {
        return self + count_axis_interval(request,
            (sxml_arena_count_interval){.first = following_axis_start(arena, node), .end = tree->node_count},
            examined);
    }
    /* The prefix includes ancestors of the reference node. For an
       attribute, use its owner as the reference, as the axis walk does. */
    const uint32_t prefix = count_axis_interval(request,
        (sxml_arena_count_interval){.first = 0, .end = reference}, examined);
    request.origin.node_index.index = reference;
    request.includes_self = false;
    uint64_t ancestor_work = 0;
    const uint32_t ancestors = sxml_arena_count_ancestors(request, &ancestor_work);
    *examined += ancestor_work;
    return self + prefix - ancestors;
}

typedef struct sxml_sibling_postings {
    uint64_t examined;
    uint32_t parent;
    sxml_name_identifier name;
    uint32_t count;
    bool matches_nodes;
    bool is_ready;
    uint32_t numbers[];
} sxml_sibling_postings;

static bool sibling_axis_follows(sxml_axis axis) {
    return axis == SXML_AXIS_FOLLOWING_SIBLING || axis == SXML_AXIS_FOLLOWING_SIBLING_OR_SELF;
}

static uint32_t sibling_number(const sxml_arena_node *node, sxml_axis axis) {
    if (sibling_axis_follows(axis)) {
        return sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_NEXT_SIBLING) ? node->next_sibling : UINT32_MAX;
    }
    return sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_PREVIOUS_SIBLING) ? node->previous_sibling : UINT32_MAX;
}

static sxml_sibling_postings *build_sibling_postings(sxml_axis_count_request request,
    const sxml_arena_node *parent, const sxml_sibling_postings *demand) {
    sxml_tree *tree = request.origin.tree;
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const uint32_t first = demand->parent + 1 + parent->attribute_count;
    uint32_t count = 0;
    for (uint32_t number = first; number != UINT32_MAX;) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
        count += matches_axis_count(node, request);
        number = sibling_number(node, SXML_AXIS_FOLLOWING_SIBLING);
    }
    if (count > (UINT32_C(1) << 23)) {
        return NULL;
    }
    void *memory = NULL;
    if (sxml_allocator_allocate(tree->optimization_allocator,
            (sxml_allocation_request){.byte_count = sizeof(*demand) + (size_t)count * sizeof(uint32_t),
                .alignment = alignof(sxml_sibling_postings)}, &memory) != SXML_STATUS_OK) {
        return NULL;
    }
    sxml_sibling_postings *postings = memory;
    *postings = *demand;
    postings->count = count;
    postings->is_ready = true;
    uint32_t position = 0;
    for (uint32_t number = first; number != UINT32_MAX;) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
        if (matches_axis_count(node, request)) {
            postings->numbers[position++] = number;
        }
        number = sibling_number(node, SXML_AXIS_FOLLOWING_SIBLING);
    }
    return postings;
}

static sxml_sibling_postings *read_sibling_postings(sxml_axis_count_request request, uint32_t parent_number,
                                                    uint64_t *work) {
    sxml_tree *tree = request.origin.tree;
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const sxml_arena_node *parent = sxml_arena_tree_get_node(arena, parent_number);
    const uint32_t span = parent->last_descendant - parent_number;
    if (span < 128 || span > (UINT32_C(1) << 19)) {
        return NULL;
    }
    const sxml_tree_optimization_slot slots[] = {
        SXML_TREE_OPTIMIZATION_SIBLING_POSTINGS_FIRST,
        SXML_TREE_OPTIMIZATION_SIBLING_POSTINGS_SECOND,
        SXML_TREE_OPTIMIZATION_SIBLING_POSTINGS_THIRD,
    };
    for (size_t index = 0; index < sizeof(slots) / sizeof(*slots); ++index) {
        void **slot = &tree->optimizations[slots[index]];
        sxml_sibling_postings *postings = *slot;
        if (postings == NULL) {
            void *memory = NULL;
            if (sxml_allocator_allocate(tree->optimization_allocator,
                    (sxml_allocation_request){.byte_count = sizeof(*postings),
                        .alignment = alignof(sxml_sibling_postings)}, &memory) != SXML_STATUS_OK) {
                return NULL;
            }
            postings = memory;
            *postings = (sxml_sibling_postings){.parent = parent_number,
                .name = request.name, .matches_nodes = request.matches_nodes};
            *slot = postings;
            return postings;
        }
        if (postings->parent != parent_number || postings->name.index != request.name.index ||
            postings->matches_nodes != request.matches_nodes) {
            continue;
        }
        if (!postings->is_ready && postings->examined != UINT64_MAX && postings->examined >= span) {
            sxml_sibling_postings *built = build_sibling_postings(request, parent, postings);
            if (built == NULL) {
                postings->examined = UINT64_MAX;
            } else {
                *work += (uint64_t)span * 2;
                sxml_allocator_release(tree->optimization_allocator, postings);
                *slot = built;
                return built;
            }
        }
        return postings;
    }
    return NULL;
}

bool sxml_arena_find_named_children(sxml_node_reference origin, sxml_name_identifier name,
                                    sxml_node_number_view *matches) {
    sxml_tree *tree = origin.tree;
    if (!tree->is_completed_arena || origin.namespace_number != 0 || name.index == 0) {
        return false;
    }
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const uint32_t number = origin.node_index.index;
    const sxml_arena_node *parent = sxml_arena_tree_get_node(arena, number);
    if (parent->node_kind != SXML_NODE_KIND_ELEMENT || parent->last_descendant - number < 65536 ||
        !sxml_arena_node_has_flag(parent, SXML_ARENA_NODE_HAS_CHILD) ||
        parent->last_child == number + 1 + parent->attribute_count) {
        return false;
    }
    const sxml_tree_optimization_slot slots[] = {
        SXML_TREE_OPTIMIZATION_NAMED_CHILDREN_FIRST, SXML_TREE_OPTIMIZATION_NAMED_CHILDREN_SECOND,
    };
    for (size_t slot_index = 0; slot_index < sizeof(slots) / sizeof(*slots); ++slot_index) {
        void **slot = &tree->optimizations[slots[slot_index]];
        sxml_sibling_postings *entry = *slot;
        if (entry == NULL) {
            void *memory = NULL;
            if (sxml_allocator_allocate(tree->optimization_allocator,
                    (sxml_allocation_request){.byte_count = sizeof(*entry),
                        .alignment = alignof(sxml_sibling_postings)}, &memory) == SXML_STATUS_OK) {
                entry = memory;
                *entry = (sxml_sibling_postings){.parent = number, .name = name};
                *slot = entry;
            }
            return false;
        }
        if (entry->parent != number || entry->name.index != name.index) {
            continue;
        }
        if (!entry->is_ready) {
            if (entry->examined == UINT64_MAX) {
                return false;
            }
            sxml_sibling_postings *built = build_sibling_postings(
                (sxml_axis_count_request){.origin = origin, .name = name}, parent, entry);
            if (built == NULL) {
                entry->examined = UINT64_MAX;
                return false;
            }
            *slot = built;
            sxml_allocator_release(tree->optimization_allocator, entry);
            entry = built;
        }
        *matches = (sxml_node_number_view){.numbers = entry->numbers, .count = entry->count};
        return true;
    }
    return false;
}

typedef struct sxml_cached_child_count {
    uint32_t parent;
    sxml_name_identifier name;
    uint32_t count;
    bool matches_nodes;
    bool is_present;
} sxml_cached_child_count;

enum { SXML_CHILD_COUNT_CACHE_CAPACITY = 16 };

static sxml_cached_child_count *child_count_cache_entry(
    sxml_axis_count_request request, const sxml_arena_node *parent) {
    const uint32_t origin = request.origin.node_index.index;
    if (parent->last_descendant - origin < 128) {
        return NULL;
    }
    sxml_tree *tree = request.origin.tree;
    sxml_cached_child_count *cache = tree->optimizations[SXML_TREE_OPTIMIZATION_CHILD_COUNTS];
    if (cache == NULL) {
        void *block = NULL;
        const size_t bytes = SXML_CHILD_COUNT_CACHE_CAPACITY * sizeof(*cache);
        if (sxml_allocator_allocate(tree->optimization_allocator,
                (sxml_allocation_request){.byte_count = bytes, .alignment = alignof(sxml_cached_child_count)},
                &block) != SXML_STATUS_OK) {
            return NULL;
        }
        cache = block;
        memset(cache, 0, bytes);
        tree->optimizations[SXML_TREE_OPTIMIZATION_CHILD_COUNTS] = cache;
    }
    const uint32_t key = origin * 5U + request.name.index * 7U + (request.matches_nodes ? 11U : 0U);
    return &cache[key & (SXML_CHILD_COUNT_CACHE_CAPACITY - 1)];
}

uint64_t sxml_arena_count_named_children(sxml_node_reference origin,
                                         sxml_named_child_count *counts, size_t count) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(origin.tree->state);
    const uint32_t parent = origin.node_index.index;
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, parent);
    uint32_t missing = 0;
    for (size_t count_index = 0; count_index < count; ++count_index) {
        const sxml_axis_count_request request = {.origin = origin, .name = counts[count_index].name};
        const sxml_cached_child_count *entry = child_count_cache_entry(request, node);
        if (entry != NULL && entry->is_present && entry->parent == parent &&
            entry->name.index == request.name.index && !entry->matches_nodes) {
            counts[count_index].count = entry->count;
        } else {
            counts[count_index].count = 0;
            missing |= UINT32_C(1) << count_index;
        }
    }
    uint64_t examined = count;
    if (missing == 0 || !sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_CHILD)) {
        return examined;
    }
    uint32_t previous = 0;
    uint32_t selected = 0;
    for (uint32_t sibling = parent + 1 + node->attribute_count; sibling != UINT32_MAX;) {
        const sxml_arena_node *child = sxml_arena_tree_get_node(arena, sibling);
        sibling = sibling_number(child, SXML_AXIS_FOLLOWING_SIBLING);
        ++examined;
        if (child->node_kind != SXML_NODE_KIND_ELEMENT) {
            continue;
        }
        if (child->node_name.index != previous) {
            previous = child->node_name.index;
            selected = 0;
            for (size_t count_index = 0; count_index < count; ++count_index) {
                if ((missing & (UINT32_C(1) << count_index)) != 0 && counts[count_index].name.index == previous) {
                    selected |= UINT32_C(1) << count_index;
                }
            }
        }
        uint32_t bits = selected;
        for (size_t count_index = 0; bits != 0; ++count_index, bits >>= 1) {
            counts[count_index].count += bits & 1U;
        }
    }
    for (size_t count_index = 0; count_index < count; ++count_index) {
        if ((missing & (UINT32_C(1) << count_index)) == 0) {
            continue;
        }
        const sxml_axis_count_request request = {.origin = origin, .name = counts[count_index].name};
        sxml_cached_child_count *entry = child_count_cache_entry(request, node);
        if (entry != NULL) {
            *entry = (sxml_cached_child_count){.parent = parent, .name = request.name,
                .count = counts[count_index].count, .is_present = true};
        }
    }
    return examined;
}

uint32_t sxml_arena_count_children_or_siblings(sxml_axis_count_request request, sxml_axis axis, uint64_t *examined) {
    sxml_tree *tree = request.origin.tree;
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const uint32_t number = request.origin.node_index.index;
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
    const uint32_t self = request.includes_self && matches_axis_count(node, request);
    *examined = 1;
    const bool reads_children = axis == SXML_AXIS_CHILD;
    uint32_t parent = number;
    uint32_t first = UINT32_MAX;
    if (reads_children) {
        if (sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_CHILD)) {
            first = number + 1 + node->attribute_count;
        }
    } else if (sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_PARENT)) {
        parent = node->parent;
        first = sibling_number(node, axis);
    }
    if (first == UINT32_MAX) {
        return self;
    }
    sxml_cached_child_count *cached = reads_children && !request.includes_self
        ? child_count_cache_entry(request, node) : NULL;
    if (cached != NULL && cached->is_present && cached->parent == number &&
        cached->name.index == request.name.index && cached->matches_nodes == request.matches_nodes) {
        return cached->count;
    }
    sxml_sibling_postings *postings = read_sibling_postings(request, parent, examined);
    if (postings != NULL && postings->is_ready) {
        if (reads_children) {
            return postings->count;
        }
        const bool follows = sibling_axis_follows(axis);
        const uint32_t split = (uint32_t)lower_node_number(postings->numbers, postings->count, number + follows);
        *examined += 32;
        return self + (follows ? postings->count - split : split);
    }
    uint32_t count = self;
    uint32_t walked = 0;
    const sxml_axis direction = reads_children ? SXML_AXIS_FOLLOWING_SIBLING : axis;
    for (uint32_t sibling = first; sibling != UINT32_MAX;) {
        const sxml_arena_node *next = sxml_arena_tree_get_node(arena, sibling);
        count += matches_axis_count(next, request);
        walked += 1;
        sibling = sibling_number(next, direction);
    }
    if (postings != NULL && postings->examined != UINT64_MAX) {
        postings->examined += walked;
    }
    if (cached != NULL) {
        *cached = (sxml_cached_child_count){.parent = number, .name = request.name, .count = count,
            .matches_nodes = request.matches_nodes, .is_present = true};
    }
    *examined += walked;
    return count;
}

uint32_t sxml_arena_count_attributes(sxml_axis_count_request request, uint64_t *examined) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(request.origin.tree->state);
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, request.origin.node_index.index);
    *examined = 1;
    if (request.name.index == 0) {
        return node->attribute_count;
    }
    *examined += node->attribute_count;
    uint32_t hint = 0;
    return sxml_arena_find_named_attribute(request.origin, request.name, &hint) != UINT32_MAX;
}

uint32_t sxml_arena_count_axis_span(const sxml_axis_span_count_request *request, uint64_t *examined) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(request->tree->state);
    uint32_t count = 0;
    *examined = request->origins.count;
    if (request->axis == SXML_AXIS_ATTRIBUTE && request->name.index != 0) {
        uint32_t hint = 0;
        for (size_t index = 0; index < request->origins.count; ++index) {
            const sxml_node_reference origin = {.tree = request->tree,
                .node_index = {.index = request->origins.numbers[index]}};
            *examined += sxml_arena_tree_get_node(arena, origin.node_index.index)->attribute_count;
            count += sxml_arena_find_named_attribute(origin, request->name, &hint) != UINT32_MAX;
        }
        return count;
    }
    const sxml_axis_count_request test = {.name = request->name, .matches_nodes = request->matches_nodes};
    for (size_t index = 0; index < request->origins.count; ++index) {
        const uint32_t origin = request->origins.numbers[index];
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, origin);
        if (request->axis == SXML_AXIS_ATTRIBUTE) {
            count += node->attribute_count;
        } else if (sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_CHILD)) {
            for (uint32_t child = origin + 1 + node->attribute_count; child != UINT32_MAX;) {
                const sxml_arena_node *candidate = sxml_arena_tree_get_node(arena, child);
                count += matches_axis_count(candidate, test);
                *examined += 1;
                child = sibling_number(candidate, SXML_AXIS_FOLLOWING_SIBLING);
            }
        }
    }
    return count;
}

typedef struct sxml_arena_id_index {
    uint64_t examined;
    uint32_t count;
    bool is_ready;
    bool has_element_ids;
    uint32_t attributes[];
} sxml_arena_id_index;

static bool is_stored_id_attribute(const sxml_arena_node *node) {
    return node->node_kind == SXML_NODE_KIND_ATTRIBUTE &&
           (node->flags & (SXML_ARENA_NODE_IS_ID | SXML_ARENA_NODE_HAS_PARENT)) ==
               (SXML_ARENA_NODE_IS_ID | SXML_ARENA_NODE_HAS_PARENT);
}

static bool is_stored_id_element(const sxml_arena_node *node) {
    return node->node_kind == SXML_NODE_KIND_ELEMENT && (node->flags & SXML_ARENA_NODE_IS_ID) != 0;
}

static int compare_id_tokens(sxml_byte_view first, sxml_byte_view second) {
    const size_t prefix = first.byte_count < second.byte_count ? first.byte_count : second.byte_count;
    const int difference = prefix == 0 ? 0 : memcmp(first.bytes, second.bytes, prefix);
    return difference != 0 ? difference : (first.byte_count > second.byte_count) - (first.byte_count < second.byte_count);
}

static bool is_id_attribute_before(const void *state, sxml_sort_pair pair) {
    const sxml_arena_tree *arena = state;
    const uint32_t left = *(const uint32_t *)pair.first;
    const uint32_t right = *(const uint32_t *)pair.second;
    const sxml_byte_view first = sxml_xml_text_trim_whitespace(sxml_arena_tree_get_node(arena, left)->content);
    const sxml_byte_view second = sxml_xml_text_trim_whitespace(sxml_arena_tree_get_node(arena, right)->content);
    const int order = compare_id_tokens(first, second);
    return order == 0 ? left < right : order < 0;
}

static sxml_arena_id_index *build_attribute_id_index(sxml_tree *tree, sxml_arena_id_index *pending) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    uint32_t count = 0;
    for (uint32_t number = 0; number < tree->node_count; ++number) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
        if (is_stored_id_element(node)) {
            pending->has_element_ids = true;
            return pending;
        }
        count += is_stored_id_attribute(node);
    }
    if (count == 0) {
        pending->is_ready = true;
        return pending;
    }
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate(tree->optimization_allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_arena_id_index) + (size_t)count * sizeof(uint32_t),
            .alignment = alignof(sxml_arena_id_index)}, &memory);
    if (status != SXML_STATUS_OK) {
        pending->examined = UINT64_MAX;
        return pending;
    }
    sxml_arena_id_index *index = memory;
    *index = (sxml_arena_id_index){.count = count, .is_ready = true};
    uint32_t position = 0;
    for (uint32_t number = 0; number < tree->node_count; ++number) {
        if (is_stored_id_attribute(sxml_arena_tree_get_node(arena, number))) {
            index->attributes[position++] = number;
        }
    }
    sxml_sort_in_place(&(sxml_sort_request){.elements = index->attributes,
        .element_count = count, .element_size = sizeof(uint32_t),
        .is_before = is_id_attribute_before, .state = arena});
    sxml_allocator_release(tree->optimization_allocator, pending);
    tree->optimizations[SXML_TREE_OPTIMIZATION_ATTRIBUTE_IDS] = index;
    return index;
}

/* Searches the ready ID attribute index of tree. */
static void find_indexed_attribute_id(const sxml_tree *tree, sxml_byte_view token, sxml_arena_id_match *match) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const sxml_arena_id_index *index = tree->optimizations[SXML_TREE_OPTIMIZATION_ATTRIBUTE_IDS];
    uint32_t first = 0;
    uint32_t end = index->count;
    while (first < end) {
        const uint32_t middle = first + (end - first) / 2;
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, index->attributes[middle]);
        const int order = compare_id_tokens(sxml_xml_text_trim_whitespace(node->content), token);
        match->examined += 1;
        if (order < 0) {
            first = middle + 1;
        } else {
            if (order == 0) {
                match->is_found = true;
                match->element.index = node->parent;
            }
            end = middle;
        }
    }
}

static bool scan_for_attribute_id(const sxml_arena_tree *arena, sxml_byte_view token, sxml_arena_id_match *match) {
    for (uint32_t number = 0; number < arena->node_count; ++number) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
        if (is_stored_id_element(node)) {
            return false;
        }
        if (is_stored_id_attribute(node) &&
            sxml_byte_view_equals(sxml_xml_text_trim_whitespace(node->content), token)) {
            match->examined += number + 1;
            match->is_found = true;
            match->element.index = node->parent;
            return true;
        }
    }
    match->examined += arena->node_count;
    return true;
}

bool sxml_arena_lookup_attribute_id(sxml_tree *tree, const sxml_arena_id_lookup *lookup,
                                   sxml_arena_id_match *match) {
    if (!tree->is_completed_arena || lookup->work_budget < 64) {
        return false;
    }
    *match = (sxml_arena_id_match){0};
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    sxml_arena_id_index *index = tree->optimizations[SXML_TREE_OPTIMIZATION_ATTRIBUTE_IDS];
    if (index != NULL && index->has_element_ids) {
        return false;
    }
    if (index != NULL && !index->is_ready && index->examined != UINT64_MAX &&
        index->examined >= (uint64_t)tree->node_count * 2 && tree->node_count <= (lookup->work_budget - 64) / 48) {
        index = build_attribute_id_index(tree, index);
        match->examined = (uint64_t)tree->node_count * 47;
    }
    if (index != NULL && index->is_ready) {
        find_indexed_attribute_id(tree, lookup->token, match);
        return true;
    }
    if (tree->node_count > lookup->work_budget - match->examined - 1 ||
        (index != NULL && index->has_element_ids)) {
        return false;
    }
    const bool handled = scan_for_attribute_id(arena, lookup->token, match);
    if (index == NULL && tree->node_count >= 128 && tree->node_count <= 1000000) {
        void *memory = NULL;
        if (sxml_allocator_allocate(tree->optimization_allocator,
            (sxml_allocation_request){.byte_count = sizeof(*index), .alignment = alignof(sxml_arena_id_index)},
            &memory) == SXML_STATUS_OK) {
            index = memory;
            *index = (sxml_arena_id_index){0};
            tree->optimizations[SXML_TREE_OPTIMIZATION_ATTRIBUTE_IDS] = index;
        }
    }
    if (index != NULL && index->examined != UINT64_MAX) {
        index->has_element_ids = !handled;
        index->examined += match->examined;
    }
    return handled;
}

static bool last_named_descendant(sxml_named_descendant_cursor cursor, uint32_t *number) {
    sxml_node_number_view matches;
    if (cursor.name.index != 0 && sxml_arena_find_named_descendants(cursor, &matches)) {
        if (matches.count == 0) {
            return false;
        }
        *number = matches.numbers[matches.count - 1];
        return true;
    }
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(cursor.tree->state);
    uint32_t examined = 0;
    for (uint32_t position = cursor.last + 1; position > cursor.next;) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, --position);
        examined += 1;
        if (node->node_kind == SXML_NODE_KIND_ELEMENT &&
            (cursor.name.index == 0 || node->node_name.index == cursor.name.index)) {
            sxml_arena_record_descendant_scan(cursor.tree, examined);
            *number = position;
            return true;
        }
    }
    sxml_arena_record_descendant_scan(cursor.tree, examined);
    return false;
}

/* A reverse axis's last item is the first preceding match in preorder. */
static bool first_named_preceding(sxml_named_descendant_cursor cursor, uint32_t *number) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(cursor.tree->state);
    while (sxml_arena_named_descendants_next(&cursor, number)) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, *number);
        if (node->last_descendant <= cursor.last) {
            return true;
        }
    }
    return false;
}

/* Start at the far end of the parent's children. The nearest node there
   is the last in axis order, regardless of the direction of that axis. */
static uint32_t last_named_sibling(sxml_axis_count_request request, sxml_axis axis) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(request.origin.tree->state);
    const uint32_t origin = request.origin.node_index.index;
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, origin);
    if (sibling_number(node, axis) != UINT32_MAX) {
        const sxml_arena_node *parent = sxml_arena_tree_get_node(arena, node->parent);
        const bool follows = sibling_axis_follows(axis);
        uint32_t candidate = follows ? parent->last_child : node->parent + 1 + parent->attribute_count;
        const sxml_axis reverse = follows ? SXML_AXIS_PRECEDING_SIBLING : SXML_AXIS_FOLLOWING_SIBLING;
        while (candidate != origin && candidate != UINT32_MAX) {
            const sxml_arena_node *sibling = sxml_arena_tree_get_node(arena, candidate);
            if (matches_axis_count(sibling, request)) {
                return candidate;
            }
            candidate = sibling_number(sibling, reverse);
        }
    }
    return request.includes_self && matches_axis_count(node, request) ? origin : UINT32_MAX;
}

bool sxml_arena_last_named_node(sxml_node_reference origin, sxml_named_axis_step step,
                               sxml_node_reference *result) {
    const sxml_axis axis = step.axis;
    const sxml_name_identifier name = step.name;
    uint32_t number = UINT32_MAX;
    if (axis == SXML_AXIS_DESCENDANT || axis == SXML_AXIS_DESCENDANT_OR_SELF) {
        if (!last_named_descendant(sxml_arena_named_descendants_start(origin, step), &number)) {
            return false;
        }
    } else if (axis == SXML_AXIS_FOLLOWING || axis == SXML_AXIS_FOLLOWING_OR_SELF ||
               axis == SXML_AXIS_PRECEDING || axis == SXML_AXIS_PRECEDING_OR_SELF) {
        sxml_tree *tree = origin.tree;
        const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
        const uint32_t origin_number = origin.node_index.index;
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, origin_number);
        const uint32_t reference = node->node_kind == SXML_NODE_KIND_ATTRIBUTE ? node->parent : origin_number;
        bool has_match;
        if (axis == SXML_AXIS_FOLLOWING || axis == SXML_AXIS_FOLLOWING_OR_SELF) {
            has_match = last_named_descendant(
                (sxml_named_descendant_cursor){.tree = tree, .name = name,
                    .next = following_axis_start(arena, node), .last = tree->node_count - 1}, &number);
        } else {
            has_match = reference != 0 && first_named_preceding(
                (sxml_named_descendant_cursor){.tree = tree, .name = name, .last = reference - 1}, &number);
        }
        if (!has_match) {
            if ((axis != SXML_AXIS_FOLLOWING_OR_SELF && axis != SXML_AXIS_PRECEDING_OR_SELF) ||
                node->node_kind != SXML_NODE_KIND_ELEMENT ||
                (name.index != 0 && name.index != node->node_name.index)) {
                return false;
            }
            number = origin_number;
        }
    } else if (axis == SXML_AXIS_PRECEDING_SIBLING || axis == SXML_AXIS_PRECEDING_SIBLING_OR_SELF ||
               sibling_axis_follows(axis)) {
        number = last_named_sibling((sxml_axis_count_request){.origin = origin, .name = name,
            .includes_self = axis == SXML_AXIS_PRECEDING_SIBLING_OR_SELF ||
                             axis == SXML_AXIS_FOLLOWING_SIBLING_OR_SELF}, axis);
        if (number == UINT32_MAX) {
            return false;
        }
    } else {
        const sxml_arena_tree *arena = sxml_arena_tree_from_state(origin.tree->state);
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, origin.node_index.index);
        const bool attribute = axis == SXML_AXIS_ATTRIBUTE;
        const sxml_node_kind kind = attribute ? SXML_NODE_KIND_ATTRIBUTE : SXML_NODE_KIND_ELEMENT;
        if (attribute && node->attribute_count != 0) {
            number = origin.node_index.index + node->attribute_count;
        } else if (!attribute && sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_CHILD)) {
            number = node->last_child;
        }
        while (number != UINT32_MAX) {
            node = sxml_arena_tree_get_node(arena, number);
            if (node->node_kind == kind && (name.index == 0 || node->node_name.index == name.index)) {
                break;
            }
            if (attribute) {
                number = number > origin.node_index.index + 1 ? number - 1 : UINT32_MAX;
            } else {
                number = sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_PREVIOUS_SIBLING)
                    ? node->previous_sibling : UINT32_MAX;
            }
        }
        if (number == UINT32_MAX) {
            return false;
        }
    }
    *result = sxml_node_reference_of_stored_node(
        (sxml_stored_node_request){.tree = origin.tree, .node_number = number});
    return true;
}

/* In preorder, all of an element's descendant text occupies one byte
   interval in the document's concatenated text. A prefix offset per
   node also handles elements with no text and empty intervals. */
typedef struct sxml_arena_string_values {
    uint64_t examined;
    bool has_offsets;
    bool has_codepoint_offsets;
    uint32_t offsets[];
} sxml_arena_string_values;

static sxml_arena_string_values *build_string_values(sxml_tree *tree) {
    enum { SXML_MAXIMUM_STRING_VALUE_BYTES = 8 * 1024 * 1024 };
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    size_t text_bytes = 0;
    for (uint32_t index = 0; index < tree->node_count; ++index) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, index);
        if (node->node_kind == SXML_NODE_KIND_TEXT) {
            if (node->content.byte_count > SXML_MAXIMUM_STRING_VALUE_BYTES - text_bytes) {
                return NULL;
            }
            text_bytes += node->content.byte_count;
        }
    }
    const size_t offset_count = (size_t)tree->node_count + 1;
    void *memory = NULL;
    if (sxml_allocator_allocate(tree->optimization_allocator,
            (sxml_allocation_request){.byte_count = sizeof(sxml_arena_string_values) +
                offset_count * 2 * sizeof(uint32_t) + text_bytes,
                .alignment = alignof(sxml_arena_string_values)}, &memory) != SXML_STATUS_OK) {
        return NULL;
    }
    sxml_arena_string_values *values = memory;
    *values = (sxml_arena_string_values){.has_offsets = true, .has_codepoint_offsets = true};
    uint32_t *codepoint_offsets = values->offsets + offset_count;
    uint8_t *bytes = (uint8_t *)(codepoint_offsets + offset_count);
    uint32_t length = 0;
    uint32_t codepoints = 0;
    for (uint32_t index = 0; index < tree->node_count; ++index) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, index);
        values->offsets[index] = length;
        codepoint_offsets[index] = codepoints;
        if (node->node_kind == SXML_NODE_KIND_TEXT && node->content.byte_count != 0) {
            memcpy(bytes + length, node->content.bytes, node->content.byte_count);
            length += (uint32_t)node->content.byte_count;
            sxml_utf8_validation validation;
            if (values->has_codepoint_offsets &&
                sxml_utf8_validate(node->content, &validation) == SXML_STATUS_OK) {
                codepoints += (uint32_t)validation.codepoint_count;
            } else {
                values->has_codepoint_offsets = false;
            }
        }
    }
    values->offsets[tree->node_count] = length;
    codepoint_offsets[tree->node_count] = codepoints;
    return values;
}

static sxml_arena_string_values *prepare_string_values(sxml_tree *tree, uint32_t examined) {
    /* The ordinary walk is cheaper on small trees or isolated reads. */
    if (tree->node_count < 1024 || tree->node_count > 1048576 ||
        tree->optimization_allocator.operations == NULL) {
        return NULL;
    }
    sxml_arena_string_values *values = tree->optimizations[SXML_TREE_OPTIMIZATION_STRING_VALUES];
    if (values != NULL && values->has_offsets) {
        return values;
    }
    if (examined < 16) {
        return NULL;
    }
    if (values == NULL) {
        void *memory = NULL;
        if (sxml_allocator_allocate(tree->optimization_allocator,
                (sxml_allocation_request){.byte_count = sizeof(*values), .alignment = alignof(sxml_arena_string_values)},
                &memory) != SXML_STATUS_OK) {
            return NULL;
        }
        values = memory;
        *values = (sxml_arena_string_values){0};
        tree->optimizations[SXML_TREE_OPTIMIZATION_STRING_VALUES] = values;
    }
    if (values->examined == UINT64_MAX) {
        return NULL;
    }
    values->examined += examined;
    if (values->examined < (uint64_t)tree->node_count * 2) {
        return NULL;
    }
    sxml_arena_string_values *built = build_string_values(tree);
    if (built == NULL) {
        values->examined = UINT64_MAX;
        return NULL;
    }
    sxml_allocator_release(tree->optimization_allocator, values);
    tree->optimizations[SXML_TREE_OPTIMIZATION_STRING_VALUES] = built;
    return built;
}

typedef struct sxml_arena_text {
    sxml_byte_view bytes;
    const sxml_arena_string_values *values;
    const uint32_t *codepoint_offsets;
    uint32_t first;
    uint32_t end;
    bool has_bytes;
} sxml_arena_text;

static bool read_arena_text(sxml_node_reference reference, sxml_arena_text *text) {
    sxml_tree *tree = reference.tree;
    const uint32_t index = reference.node_index.index;
    if (tree == NULL || !tree->is_completed_arena ||
        reference.namespace_number != 0 || index >= tree->node_count) {
        return false;
    }
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, index);
    if (node->node_kind != SXML_NODE_KIND_ELEMENT && node->node_kind != SXML_NODE_KIND_DOCUMENT) {
        *text = (sxml_arena_text){.bytes = node->content, .has_bytes = true};
        return true;
    }
    if (!sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_CHILD)) {
        *text = (sxml_arena_text){.has_bytes = true};
        return true;
    }
    const uint32_t first = index + 1 + node->attribute_count;
    const uint32_t end = node->last_descendant + 1;
    if (first + 1 == end) {
        const sxml_arena_node *child = sxml_arena_tree_get_node(arena, first);
        *text = (sxml_arena_text){
            .bytes = child->node_kind == SXML_NODE_KIND_TEXT ? child->content : (sxml_byte_view){0},
            .has_bytes = true};
        return true;
    }
    const sxml_arena_string_values *values = prepare_string_values(tree, end - first);
    if (values == NULL) {
        *text = (sxml_arena_text){.first = first, .end = end};
        return true;
    }
    const size_t offset_count = (size_t)tree->node_count + 1;
    const uint32_t *codepoint_offsets = values->offsets + offset_count;
    const uint8_t *bytes = (const uint8_t *)(codepoint_offsets + offset_count);
    *text = (sxml_arena_text){
        .bytes = {.bytes = bytes + values->offsets[first],
                  .byte_count = values->offsets[end] - values->offsets[first]},
        .values = values,
        .codepoint_offsets = values->has_codepoint_offsets ? codepoint_offsets : NULL,
        .first = first, .end = end, .has_bytes = true};
    return true;
}

bool sxml_arena_read_string_value(sxml_node_reference reference, sxml_byte_view *text) {
    sxml_arena_text value;
    if (!read_arena_text(reference, &value) || !value.has_bytes) {
        return false;
    }
    *text = value.bytes;
    return true;
}

bool sxml_arena_read_string_length(sxml_node_reference reference, size_t *length) {
    sxml_arena_text value;
    if (!read_arena_text(reference, &value)) {
        return false;
    }
    if (value.codepoint_offsets != NULL) {
        *length = value.codepoint_offsets[value.end] - value.codepoint_offsets[value.first];
        return true;
    }
    if (value.has_bytes) {
        sxml_utf8_validation validation;
        if (sxml_utf8_validate(value.bytes, &validation) != SXML_STATUS_OK) {
            return false;
        }
        *length = validation.codepoint_count;
        return true;
    }
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(reference.tree->state);
    size_t count = 0;
    for (uint32_t index = value.first; index < value.end; ++index) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, index);
        if (node->node_kind == SXML_NODE_KIND_TEXT) {
            sxml_utf8_validation validation;
            if (sxml_utf8_validate(node->content, &validation) != SXML_STATUS_OK ||
                validation.codepoint_count > SIZE_MAX - count) {
                return false;
            }
            count += validation.codepoint_count;
        }
    }
    *length = count;
    return true;
}

/* KMP's state can continue through several text nodes. An entire pattern
   must fit in the fixed table before the plan is allowed to run. */
typedef struct sxml_text_search {
    sxml_byte_view needle;
    size_t matched;
    bool found;
    uint8_t prefix[SXML_ARENA_TEXT_NEEDLE_CAPACITY];
} sxml_text_search;

static size_t advance_text_search(const sxml_text_search *search, size_t matched, uint8_t byte) {
    while (matched != 0 && byte != search->needle.bytes[matched]) {
        matched = search->prefix[matched - 1];
    }
    return matched + (byte == search->needle.bytes[matched]);
}

static size_t search_text_bytes(sxml_text_search *search, sxml_byte_view bytes) {
    for (size_t index = 0; index < bytes.byte_count; ++index) {
        search->matched = advance_text_search(search, search->matched, bytes.bytes[index]);
        if (search->matched == search->needle.byte_count) {
            search->found = true;
            return index + 1;
        }
    }
    return bytes.byte_count;
}

static sxml_text_search text_search_start(sxml_byte_view needle) {
    sxml_text_search search = {.needle = needle, .found = needle.byte_count == 0};
    for (size_t index = 1; index < needle.byte_count; ++index) {
        search.prefix[index] = (uint8_t)advance_text_search(
            &search, search.prefix[index - 1], needle.bytes[index]);
    }
    return search;
}

/* For each preorder boundary, record the end of the first match whose
   start is at or after its byte offset. */
typedef struct sxml_arena_text_matches {
    uint64_t examined;
    size_t needle_length;
    uint8_t needle[SXML_ARENA_TEXT_NEEDLE_CAPACITY];
    bool has_ends;
    uint32_t ends[];
} sxml_arena_text_matches;

static bool same_needle(const sxml_arena_text_matches *matches, sxml_byte_view needle) {
    return matches->needle_length == needle.byte_count &&
           memcmp(matches->needle, needle.bytes, needle.byte_count) == 0;
}

static sxml_arena_text_matches *build_text_matches(sxml_tree *tree,
    const sxml_arena_string_values *values, const sxml_arena_text_matches *demand) {
    const size_t count = (size_t)tree->node_count + 1;
    void *memory = NULL;
    if (sxml_allocator_allocate(tree->optimization_allocator,
            (sxml_allocation_request){.byte_count = sizeof(*demand) + count * sizeof(uint32_t),
                                      .alignment = alignof(sxml_arena_text_matches)}, &memory) != SXML_STATUS_OK) {
        return NULL;
    }
    sxml_arena_text_matches *matches = memory;
    *matches = *demand;
    matches->has_ends = true;
    uint8_t reversed[SXML_ARENA_TEXT_NEEDLE_CAPACITY];
    const size_t length = demand->needle_length;
    for (size_t index = 0; index < length; ++index) {
        reversed[index] = demand->needle[length - index - 1];
    }
    const sxml_text_search search = text_search_start(
        (sxml_byte_view){.bytes = reversed, .byte_count = length});
    const uint8_t *bytes = (const uint8_t *)(values->offsets + count * 2);
    uint32_t position = values->offsets[tree->node_count];
    uint32_t next_end = UINT32_MAX;
    size_t matched = 0;
    for (size_t boundary = count; boundary != 0;) {
        boundary -= 1;
        while (position > values->offsets[boundary]) {
            position -= 1;
            matched = advance_text_search(&search, matched, bytes[position]);
            if (matched == length) {
                next_end = position + (uint32_t)length;
                matched = search.prefix[length - 1];
            }
        }
        matches->ends[boundary] = next_end;
    }
    return matches;
}

/* A stored text of tree, searched for needle. */
typedef struct sxml_arena_text_query {
    sxml_tree *tree;
    const sxml_arena_text *text;
    sxml_byte_view needle;
} sxml_arena_text_query;

static sxml_arena_answer cached_text_match(const sxml_arena_text_query *query) {
    sxml_tree *tree = query->tree;
    const sxml_arena_text *text = query->text;
    sxml_arena_text_matches *matches = tree->optimizations[SXML_TREE_OPTIMIZATION_TEXT_MATCHES];
    if (matches == NULL || !same_needle(matches, query->needle)) {
        return SXML_ARENA_ANSWER_UNDECIDED;
    }
    const sxml_arena_string_values *values = text->values;
    if (!matches->has_ends) {
        if (matches->examined == UINT64_MAX ||
            matches->examined < (uint64_t)values->offsets[tree->node_count] * 2) {
            return SXML_ARENA_ANSWER_UNDECIDED;
        }
        sxml_arena_text_matches *built = build_text_matches(tree, values, matches);
        if (built == NULL) {
            matches->examined = UINT64_MAX;
            return SXML_ARENA_ANSWER_UNDECIDED;
        }
        sxml_allocator_release(tree->optimization_allocator, matches);
        tree->optimizations[SXML_TREE_OPTIMIZATION_TEXT_MATCHES] = built;
        matches = built;
    }
    return matches->ends[text->first] <= values->offsets[text->end] ? SXML_ARENA_ANSWER_YES
                                                                    : SXML_ARENA_ANSWER_NO;
}

static void record_text_scan(sxml_tree *tree, sxml_byte_view needle, size_t examined) {
    if (examined < 64) {
        return;
    }
    sxml_arena_text_matches *demand = tree->optimizations[SXML_TREE_OPTIMIZATION_TEXT_MATCHES];
    if (demand == NULL) {
        void *memory = NULL;
        if (sxml_allocator_allocate(tree->optimization_allocator,
                (sxml_allocation_request){.byte_count = sizeof(*demand),
                    .alignment = alignof(sxml_arena_text_matches)}, &memory) != SXML_STATUS_OK) {
            return;
        }
        demand = memory;
        *demand = (sxml_arena_text_matches){0};
        tree->optimizations[SXML_TREE_OPTIMIZATION_TEXT_MATCHES] = demand;
    }
    if (demand->has_ends || demand->examined == UINT64_MAX) {
        return;
    }
    if (!same_needle(demand, needle)) {
        demand->examined = 0;
        demand->needle_length = needle.byte_count;
        memcpy(demand->needle, needle.bytes, needle.byte_count);
    }
    demand->examined += examined;
}

sxml_arena_answer sxml_arena_read_string_contains(sxml_node_reference reference, sxml_byte_view needle) {
    sxml_arena_text value;
    if (needle.byte_count > SXML_ARENA_TEXT_NEEDLE_CAPACITY || !read_arena_text(reference, &value)) {
        return SXML_ARENA_ANSWER_UNDECIDED;
    }
    const bool can_index = value.codepoint_offsets != NULL && needle.byte_count != 0;
    if (can_index) {
        const sxml_arena_answer cached = cached_text_match(
            &(sxml_arena_text_query){.tree = reference.tree, .text = &value, .needle = needle});
        if (cached != SXML_ARENA_ANSWER_UNDECIDED) {
            return cached;
        }
    }
    sxml_text_search search = text_search_start(needle);
    if (value.has_bytes) {
        sxml_utf8_validation validation;
        if (value.codepoint_offsets == NULL && sxml_utf8_validate(value.bytes, &validation) != SXML_STATUS_OK) {
            return SXML_ARENA_ANSWER_UNDECIDED;
        }
        if (!search.found && needle.byte_count <= value.bytes.byte_count) {
            const size_t examined = search_text_bytes(&search, value.bytes);
            if (can_index) {
                record_text_scan(reference.tree, needle, examined);
            }
        }
    } else {
        const sxml_arena_tree *arena = sxml_arena_tree_from_state(reference.tree->state);
        for (uint32_t index = value.first; index < value.end;) {
            const sxml_arena_node *node = sxml_arena_tree_get_node(arena, index);
            if (node->node_kind == SXML_NODE_KIND_TEXT) {
                sxml_utf8_validation validation;
                if (sxml_utf8_validate(node->content, &validation) != SXML_STATUS_OK) {
                    return SXML_ARENA_ANSWER_UNDECIDED;
                }
                if (!search.found) {
                    (void)search_text_bytes(&search, node->content);
                }
            }
            index += 1 + node->attribute_count;
        }
    }
    return search.found ? SXML_ARENA_ANSWER_YES : SXML_ARENA_ANSWER_NO;
}

bool sxml_arena_flat_untyped_text(sxml_node_reference reference, sxml_byte_view *text) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(reference.tree->state);
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, reference.node_index.index);
    if (node->node_kind == SXML_NODE_KIND_ATTRIBUTE &&
        node->type_annotation.index == SXML_TYPE_XS_UNTYPED_ATOMIC) {
        *text = node->content;
        return true;
    }
    if (node->node_kind != SXML_NODE_KIND_ELEMENT ||
        node->type_annotation.index != SXML_TYPE_XS_UNTYPED ||
        sxml_arena_node_has_flag(node, SXML_ARENA_NODE_IS_NILLED)) {
        return false;
    }
    if (!sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_CHILD)) {
        *text = SXML_BYTE_VIEW_FROM_LITERAL("");
        return true;
    }
    const sxml_arena_node *child = sxml_arena_tree_get_node(
        arena, reference.node_index.index + 1 + node->attribute_count);
    if (child->node_kind != SXML_NODE_KIND_TEXT ||
        sxml_arena_node_has_flag(child, SXML_ARENA_NODE_HAS_NEXT_SIBLING)) {
        return false;
    }
    *text = child->content;
    return true;
}

/* row is a stored element of arena. */
static inline const sxml_arena_node *find_stored_attribute(const sxml_arena_tree *arena,
    uint32_t row, sxml_attribute_probe probe) {
    const uint32_t count = sxml_arena_tree_get_node(arena, row)->attribute_count;
    const sxml_name_identifier name = probe.name;
    uint32_t offset = *probe.offset_hint;
    const sxml_arena_node *attribute = NULL;
    if (offset != 0 && offset <= count) {
        const sxml_arena_node *candidate = sxml_arena_tree_get_node(arena, row + offset);
        if (candidate->node_name.index == name.index) {
            attribute = candidate;
        }
    }
    if (attribute == NULL) {
        for (offset = 1; offset <= count; ++offset) {
            const sxml_arena_node *candidate = sxml_arena_tree_get_node(arena, row + offset);
            if (candidate->node_name.index == name.index) {
                attribute = candidate;
                break;
            }
        }
    }
    if (attribute != NULL) {
        *probe.offset_hint = offset;
    }
    return attribute;
}

static const sxml_arena_node *find_named_attribute(sxml_node_reference origin, sxml_attribute_probe probe) {
    if (origin.tree == NULL || !origin.tree->is_completed_arena ||
        origin.namespace_number != 0 || origin.node_index.index >= origin.tree->node_count) {
        return NULL;
    }
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(origin.tree->state);
    const uint32_t row = origin.node_index.index;
    const sxml_arena_node *element = sxml_arena_tree_get_node(arena, row);
    return element->node_kind == SXML_NODE_KIND_ELEMENT
        ? find_stored_attribute(arena, row, probe) : NULL;
}

bool sxml_arena_next_child_attribute(sxml_named_axis_cursor *cursor, const sxml_child_attribute_scan *scan,
                                     sxml_stored_child_attribute *value) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(cursor->tree->state);
    uint64_t *examined = scan->examined;
    while (cursor->next != UINT32_MAX && *examined <= scan->budget) {
        const uint32_t row = cursor->next;
        const sxml_arena_node *element = sxml_arena_tree_get_node(arena, row);
        cursor->next = sxml_arena_node_has_flag(element, SXML_ARENA_NODE_HAS_NEXT_SIBLING)
            ? element->next_sibling : UINT32_MAX;
        *examined += 1;
        if ((cursor->name.index != 0 && element->node_name.index != cursor->name.index) ||
            element->node_kind != SXML_NODE_KIND_ELEMENT) {
            continue;
        }
        const sxml_arena_node *attribute = find_stored_attribute(arena, row, scan->attribute);
        if (attribute != NULL) {
            *value = (sxml_stored_child_attribute){.row = row, .text = attribute->content,
                .is_untyped = attribute->type_annotation.index == SXML_TYPE_XS_UNTYPED_ATOMIC};
            return true;
        }
    }
    return false;
}

uint32_t sxml_arena_find_named_attribute(sxml_node_reference origin, sxml_name_identifier name, uint32_t *hint) {
    return find_named_attribute(origin, (sxml_attribute_probe){.name = name, .offset_hint = hint}) == NULL
        ? UINT32_MAX : origin.node_index.index + *hint;
}

bool sxml_arena_flat_untyped_attribute(sxml_node_reference origin, sxml_attribute_probe probe,
                                       sxml_byte_view *text) {
    const sxml_arena_node *attribute = find_named_attribute(origin, probe);
    if (attribute == NULL || attribute->type_annotation.index != SXML_TYPE_XS_UNTYPED_ATOMIC) {
        return false;
    }
    *text = attribute->content;
    return true;
}

bool sxml_arena_integer_attribute_text(sxml_node_reference origin, sxml_attribute_probe probe,
                                        sxml_byte_view *text) {
    const sxml_arena_node *attribute = find_named_attribute(origin, probe);
    if (attribute == NULL) {
        return false;
    }
    const uint32_t type = attribute->type_annotation.index;
    if (type != SXML_TYPE_XS_UNTYPED_ATOMIC &&
        (type < SXML_TYPE_XS_INTEGER || type > SXML_TYPE_XS_POSITIVE_INTEGER)) {
        return false;
    }
    *text = attribute->content;
    return true;
}

sxml_arena_answer sxml_arena_test_simple_node(sxml_node_reference reference, const sxml_node_test *test) {
    if (reference.tree == NULL || !reference.tree->is_completed_arena ||
        reference.namespace_number != 0 || reference.node_index.index >= reference.tree->node_count ||
        test->type_annotation.index != SXML_TYPE_NONE ||
        test->document_element_test.index != SXML_TYPE_NONE || test->is_schema_declaration) {
        return SXML_ARENA_ANSWER_UNDECIDED;
    }
    const sxml_name_test_kind names = test->name_test.name_test_kind;
    if (names != SXML_NAME_TEST_KIND_ANY_NAME && names != SXML_NAME_TEST_KIND_EXPANDED_NAME) {
        return SXML_ARENA_ANSWER_UNDECIDED;
    }
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(reference.tree->state);
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, reference.node_index.index);
    const bool matches = test->node_kind == SXML_NODE_KIND_ANY ||
               (test->node_kind == node->node_kind &&
                (names == SXML_NAME_TEST_KIND_ANY_NAME ||
                 (node->node_name.index != 0 && node->node_name.index == test->name_test.expanded_name.index)));
    return matches ? SXML_ARENA_ANSWER_YES : SXML_ARENA_ANSWER_NO;
}

static sxml_status sxml_arena_tree_describe_node(
    void *state, sxml_node_index node_index,
    sxml_node_description *description) {
    const sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    const sxml_arena_node *node =
        sxml_arena_tree_get_node(arena_tree, node_index.index);
    bool has_children = sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_CHILD);
    *description = (sxml_node_description){
        .node_kind = (sxml_node_kind)node->node_kind,
        .node_name = node->node_name,
        .namespace_prefix = node->namespace_prefix,
        .has_parent = sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_PARENT),
        .parent = {.index = node->parent},
        .last_descendant = {.index = node->last_descendant},
        .attribute_count = node->attribute_count,
        .has_children = has_children,
        .first_child = {.index = has_children ? node_index.index + 1 +
                                                    node->attribute_count
                                              : 0},
        .last_child = {.index = node->last_child},
        .has_previous_sibling =
            sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_PREVIOUS_SIBLING),
        .previous_sibling = {.index = node->previous_sibling},
        .has_next_sibling =
            sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_NEXT_SIBLING),
        .next_sibling = {.index = node->next_sibling},
        .type_annotation = node->type_annotation,
        .is_id = sxml_arena_node_has_flag(node, SXML_ARENA_NODE_IS_ID),
        .is_idrefs = sxml_arena_node_has_flag(node, SXML_ARENA_NODE_IS_IDREFS),
        .is_nilled = sxml_arena_node_has_flag(node, SXML_ARENA_NODE_IS_NILLED),
        .is_cdata_section = sxml_arena_node_has_flag(node, SXML_ARENA_NODE_IS_CDATA_SECTION),
        .disables_output_escaping =
            sxml_arena_node_has_flag(node, SXML_ARENA_NODE_DISABLES_OUTPUT_ESCAPING),
    };
    return SXML_STATUS_OK;
}

static sxml_status sxml_arena_tree_get_node_content(void *state,
                                                    sxml_node_index node_index,
                                                    sxml_byte_view *content) {
    const sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    const sxml_arena_node *node =
        sxml_arena_tree_get_node(arena_tree, node_index.index);
    if (node->node_kind == SXML_NODE_KIND_DOCUMENT ||
        node->node_kind == SXML_NODE_KIND_ELEMENT) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *content = node->content;
    return SXML_STATUS_OK;
}

/* The first lookup records demand without building anything. The second
   makes a document-wide hash index and a conservative child-name summary.
   The offsets delimit each bucket's sorted attribute numbers. No XDM
   values are retained. */
typedef struct sxml_arena_attribute_index {
    uint32_t bucket_count;
    uint32_t typed_names;
    uint32_t offsets[];
} sxml_arena_attribute_index;

/* One direct child axis. Each bucket is a list in document order. After
   the bucket array come the entries referenced by those lists. */
typedef struct sxml_local_attribute_entry {
    uint32_t attribute_number;
    uint32_t next_entry;
} sxml_local_attribute_entry;

typedef struct sxml_local_attribute_index {
    sxml_node_index parent;
    sxml_name_identifier element_name;
    sxml_name_identifier attribute_name;
    uint32_t bucket_mask;
    uint32_t buckets[];
} sxml_local_attribute_index;

static sxml_local_attribute_entry *local_index_entries(sxml_local_attribute_index *index) {
    return (sxml_local_attribute_entry *)(index->buckets + index->bucket_mask + 1);
}

static uint32_t find_local_attribute(sxml_node_reference child, sxml_name_identifier name) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(child.tree->state);
    const uint32_t number = child.node_index.index;
    const sxml_arena_node *element = sxml_arena_tree_get_node(arena, number);
    for (uint32_t attribute_offset = 1; attribute_offset <= element->attribute_count; ++attribute_offset) {
        if (sxml_arena_tree_get_node(arena, number + attribute_offset)->node_name.index == name.index) {
            return number + attribute_offset;
        }
    }
    return 0;
}

static bool count_local_attributes(const sxml_arena_attribute_lookup *request, uint32_t *count) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(request->parent.tree->state);
    sxml_named_axis_cursor children;
    sxml_arena_named_axis_start(request->parent, (sxml_named_axis_step){.axis = SXML_AXIS_CHILD, .name = request->element_name}, &children);
    *count = 0;
    sxml_node_reference child;
    while (sxml_arena_named_axis_next(&children, &child)) {
        const uint32_t attribute = find_local_attribute(child, request->attribute_name);
        if (attribute != 0) {
            if (sxml_arena_tree_get_node(arena, attribute)->type_annotation.index != SXML_TYPE_XS_UNTYPED_ATOMIC) {
                return false;
            }
            ++*count;
        }
    }
    return true;
}

static uint32_t local_attribute_bucket(const sxml_local_attribute_index *index, sxml_byte_view text) {
    return (uint32_t)(sxml_hash_table_bytes(index->attribute_name.index, text) & index->bucket_mask);
}

static void index_local_attributes(sxml_local_attribute_index *index, const sxml_arena_attribute_lookup *request) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(request->parent.tree->state);
    const sxml_arena_node *parent = sxml_arena_tree_get_node(arena, request->parent.node_index.index);
    uint32_t number = sxml_arena_node_has_flag(parent, SXML_ARENA_NODE_HAS_CHILD) ? parent->last_child : UINT32_MAX;
    sxml_local_attribute_entry *entries = local_index_entries(index);
    uint32_t count = 0;
    while (number != UINT32_MAX) {
        const sxml_arena_node *child = sxml_arena_tree_get_node(arena, number);
        if (child->node_kind == SXML_NODE_KIND_ELEMENT && child->node_name.index == request->element_name.index) {
            const sxml_node_reference child_ref = sxml_node_reference_of_stored_node(
                (sxml_stored_node_request){.tree = request->parent.tree, .node_number = number});
            const uint32_t attribute = find_local_attribute(child_ref, request->attribute_name);
            if (attribute != 0) {
                const uint32_t bucket = local_attribute_bucket(index, sxml_arena_tree_get_node(arena, attribute)->content);
                entries[count] = (sxml_local_attribute_entry){.attribute_number = attribute,
                    .next_entry = index->buckets[bucket]};
                index->buckets[bucket] = ++count;
            }
        }
        number = sxml_arena_node_has_flag(child, SXML_ARENA_NODE_HAS_PREVIOUS_SIBLING)
            ? child->previous_sibling : UINT32_MAX;
    }
}

enum {
    SXML_GLOBAL_ATTRIBUTE_INDEX_MAX_NODES = 500000,
    SXML_LOCAL_ATTRIBUTE_INDEX_MAX_ENTRIES = 1 << 23,
};

static sxml_local_attribute_index *build_local_attribute_index(const sxml_arena_attribute_lookup *request) {
    uint32_t count;
    if (!count_local_attributes(request, &count) || count > SXML_LOCAL_ATTRIBUTE_INDEX_MAX_ENTRIES) {
        return NULL;
    }
    uint32_t bucket_count = 8;
    while (bucket_count < count) {
        bucket_count *= 2;
    }
    void *memory = NULL;
    if (sxml_allocator_allocate(request->parent.tree->optimization_allocator,
            (sxml_allocation_request){.byte_count = sizeof(sxml_local_attribute_index) +
                (size_t)bucket_count * sizeof(uint32_t) + (size_t)count * sizeof(sxml_local_attribute_entry),
                .alignment = alignof(sxml_local_attribute_index)},
            &memory) != SXML_STATUS_OK) {
        return NULL;
    }
    sxml_local_attribute_index *index = memory;
    *index = (sxml_local_attribute_index){.parent = request->parent.node_index,
        .element_name = request->element_name, .attribute_name = request->attribute_name,
        .bucket_mask = bucket_count - 1};
    memset(index->buckets, 0, bucket_count * sizeof(uint32_t));
    index_local_attributes(index, request);
    return index;
}

/* Large trees can afford to index one column under a particular parent,
   without building a summary or hashing attributes for the whole tree.
   Observe one probe before constructing the index. */
static sxml_local_attribute_index *find_large_local_attribute(const sxml_arena_attribute_lookup *request) {
    sxml_tree *tree = request->parent.tree;
    const sxml_tree_optimization_slot slots[] = {
        SXML_TREE_OPTIMIZATION_LARGE_ATTRIBUTE_FIRST, SXML_TREE_OPTIMIZATION_LARGE_ATTRIBUTE_SECOND,
    };
    for (size_t slot_index = 0; slot_index < sizeof(slots) / sizeof(*slots); ++slot_index) {
        void **slot = &tree->optimizations[slots[slot_index]];
        sxml_local_attribute_index *index = *slot;
        if (index == NULL) {
            if (request->only_if_built) {
                continue;
            }
            const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
            const uint32_t origin = request->parent.node_index.index;
            const sxml_arena_node *parent = sxml_arena_tree_get_node(arena, origin);
            if (parent->last_descendant - origin < 1024) {
                return NULL;
            }
            void *memory = NULL;
            if (sxml_allocator_allocate(tree->optimization_allocator,
                    (sxml_allocation_request){.byte_count = sizeof(*index),
                        .alignment = alignof(sxml_local_attribute_index)}, &memory) == SXML_STATUS_OK) {
                index = memory;
                *index = (sxml_local_attribute_index){.parent = request->parent.node_index,
                    .element_name = request->element_name, .attribute_name = request->attribute_name};
                *slot = index;
            }
            return NULL;
        }
        if (index->parent.index != request->parent.node_index.index ||
            index->element_name.index != request->element_name.index ||
            index->attribute_name.index != request->attribute_name.index) {
            continue;
        }
        if (index->bucket_mask == UINT32_MAX) {
            return NULL;
        }
        if (index->bucket_mask != 0) {
            return index;
        }
        if (request->only_if_built) {
            return NULL;
        }
        sxml_local_attribute_index *built = build_local_attribute_index(request);
        if (built == NULL) {
            index->bucket_mask = UINT32_MAX;
            return NULL;
        }
        *slot = built;
        sxml_allocator_release(tree->optimization_allocator, index);
        return built;
    }
    return NULL;
}

static bool lookup_local_attribute(const sxml_arena_attribute_lookup *request,
                                   sxml_arena_attribute_matches *matches) {
    sxml_tree *tree = request->parent.tree;
    const bool is_large = tree->node_count > SXML_GLOBAL_ATTRIBUTE_INDEX_MAX_NODES;
    sxml_local_attribute_index *index = is_large ? find_large_local_attribute(request) :
        tree->optimizations[SXML_TREE_OPTIMIZATION_LOCAL_ATTRIBUTE_INDEX];
    if (index == NULL && !is_large && !request->only_if_built) {
        const sxml_arena_attribute_index *global = tree->optimizations[SXML_TREE_OPTIMIZATION_ATTRIBUTE_INDEX];
        if (global != NULL && global->bucket_count != 0) {
            return false;
        }
        index = build_local_attribute_index(request);
        tree->optimizations[SXML_TREE_OPTIMIZATION_LOCAL_ATTRIBUTE_INDEX] = index;
    }
    if (index == NULL || index->parent.index != request->parent.node_index.index ||
        index->element_name.index != request->element_name.index ||
        index->attribute_name.index != request->attribute_name.index) {
        return false;
    }
    *matches = (sxml_arena_attribute_matches){.request = *request,
        .next_attribute = index->buckets[local_attribute_bucket(index, request->value)],
        .local_entries = local_index_entries(index)};
    return true;
}

static size_t attribute_bucket(const sxml_arena_attribute_index *index, sxml_name_identifier name,
                                sxml_byte_view value) {
    return sxml_hash_table_bytes(name.index, value) & (index->bucket_count - 1);
}

static uint32_t arena_attribute_count(const sxml_arena_tree *arena) {
    uint32_t count = 0;
    for (uint32_t number = 0; number < arena->node_count;) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
        count += node->attribute_count;
        number += 1 + node->attribute_count;
    }
    return count;
}

static sxml_arena_attribute_index *build_attribute_index(sxml_tree *tree) {
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const uint32_t node_count = sxml_tree_get_node_count(tree);
    const uint32_t attribute_count = arena_attribute_count(arena);
    uint32_t bucket_count = 64;
    while (bucket_count < attribute_count) {
        bucket_count *= 2;
    }
    const size_t summary_count = (size_t)bucket_count + 1 + node_count;
    const size_t entry_count = summary_count + attribute_count;
    const size_t byte_count = sizeof(sxml_arena_attribute_index) + entry_count * sizeof(uint32_t);
    void *memory = NULL;
    if (sxml_allocator_allocate(tree->optimization_allocator,
                                (sxml_allocation_request){
                                    .byte_count = byte_count,
                                    .alignment = alignof(sxml_arena_attribute_index)},
                                &memory) != SXML_STATUS_OK) {
        return NULL;
    }
    sxml_arena_attribute_index *index = memory;
    *index = (sxml_arena_attribute_index){.bucket_count = bucket_count};
    memset(index->offsets, 0, summary_count * sizeof(uint32_t));
    uint32_t *child_names = index->offsets + bucket_count + 1;
    uint32_t *postings = child_names + node_count;
    for (uint32_t number = 0; number < node_count; ++number) {
        const sxml_arena_node *node = sxml_arena_tree_get_node(arena, number);
        if (!sxml_arena_node_has_flag(node, SXML_ARENA_NODE_HAS_PARENT)) {
            continue;
        }
        if (node->node_kind == SXML_NODE_KIND_ELEMENT) {
            child_names[node->parent] |= sxml_arena_name_summary_bit(node->node_name);
        } else if (node->node_kind == SXML_NODE_KIND_ATTRIBUTE) {
            if (node->type_annotation.index != SXML_TYPE_XS_UNTYPED_ATOMIC) {
                index->typed_names |= sxml_arena_name_summary_bit(node->node_name);
                continue;
            }
            const size_t bucket = attribute_bucket(index, node->node_name, node->content);
            ++index->offsets[bucket];
            /* Attributes have no children. Their unused summary slots
               hold the bucket numbers during construction. */
            child_names[number] = (uint32_t)bucket + 1;
        }
    }
    uint32_t end = 0;
    for (uint32_t bucket = 0; bucket < bucket_count; ++bucket) {
        end += index->offsets[bucket];
        index->offsets[bucket] = end;
    }
    index->offsets[bucket_count] = end;
    for (uint32_t number = node_count; number != 0;) {
        const uint32_t bucket = child_names[--number];
        if (bucket != 0 && sxml_arena_tree_get_node(arena, number)->node_kind == SXML_NODE_KIND_ATTRIBUTE) {
            child_names[number] = 0;
            postings[--index->offsets[bucket - 1]] = number;
        }
    }
    return index;
}

/* Seek within the hash bucket before inspecting any attribute values.
   Both axes exclude the origin and its own attributes. */
static sxml_node_number_view attribute_postings(const sxml_arena_attribute_index *index,
                                                const sxml_arena_attribute_lookup *request) {
    const sxml_tree *tree = request->parent.tree;
    const uint32_t *child_names = index->offsets + index->bucket_count + 1;
    const uint32_t origin = request->parent.node_index.index;
    if (!request->selects_descendants &&
        (child_names[origin] & sxml_arena_name_summary_bit(request->element_name)) == 0) {
        return (sxml_node_number_view){0};
    }
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const sxml_arena_node *node = sxml_arena_tree_get_node(arena, origin);
    const uint32_t from = origin + node->attribute_count + 1;
    const uint32_t through = node->last_descendant;
    if (from > through) {
        return (sxml_node_number_view){0};
    }
    const size_t bucket = attribute_bucket(index, request->attribute_name, request->value);
    const uint32_t *numbers = child_names + tree->node_count + index->offsets[bucket];
    const size_t count = index->offsets[bucket + 1] - index->offsets[bucket];
    if (count == 0) {
        return (sxml_node_number_view){0};
    }
    const size_t first = numbers[0] >= from ? 0 : lower_node_number(numbers, count, from);
    const size_t end = first == count || numbers[count - 1] <= through ? count :
        first + lower_node_number(numbers + first, count - first, through + 1);
    return (sxml_node_number_view){.numbers = numbers + first, .count = end - first};
}

bool sxml_arena_tree_lookup_attribute(const sxml_arena_attribute_lookup *request,
                                      sxml_arena_attribute_matches *matches) {
    sxml_tree *tree = request->parent.tree;
    if (!tree->is_completed_arena || request->parent.namespace_number != 0 ||
        sxml_tree_get_node_count(tree) < 64) {
        return false;
    }
    if (!request->selects_descendants && lookup_local_attribute(request, matches)) {
        return true;
    }
    if (tree->node_count > SXML_GLOBAL_ATTRIBUTE_INDEX_MAX_NODES) {
        return false;
    }
    sxml_arena_attribute_index *index = tree->optimizations[SXML_TREE_OPTIMIZATION_ATTRIBUTE_INDEX];
    if (request->only_if_built && (index == NULL || index->bucket_count == 0)) {
        return false;
    }
    if (index == NULL) {
        void *memory = NULL;
        if (sxml_allocator_allocate(tree->optimization_allocator,
                                    (sxml_allocation_request){
                                        .byte_count = sizeof(sxml_arena_attribute_index),
                                        .alignment = alignof(sxml_arena_attribute_index)},
                                    &memory) == SXML_STATUS_OK) {
            sxml_arena_attribute_index *seen = memory;
            *seen = (sxml_arena_attribute_index){0};
            tree->optimizations[SXML_TREE_OPTIMIZATION_ATTRIBUTE_INDEX] = seen;
        }
        return false;
    }
    if (index->bucket_count == 0) {
        sxml_arena_attribute_index *built = build_attribute_index(tree);
        if (built == NULL) {
            return false;
        }
        sxml_allocator_release(tree->optimization_allocator, index);
        index = built;
        tree->optimizations[SXML_TREE_OPTIMIZATION_ATTRIBUTE_INDEX] = index;
    }
    if ((index->typed_names & sxml_arena_name_summary_bit(request->attribute_name)) != 0) {
        return false;
    }
    const sxml_node_number_view postings = attribute_postings(index, request);
    *matches = (sxml_arena_attribute_matches){.request = *request, .current_posting = postings.numbers,
        .end_posting = postings.count == 0 ? postings.numbers : postings.numbers + postings.count};
    return true;
}

static bool next_local_attribute(sxml_arena_attribute_matches *matches, sxml_node_reference *element) {
    sxml_tree *tree = matches->request.parent.tree;
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    while (matches->next_attribute != 0) {
        const sxml_local_attribute_entry *entry = &matches->local_entries[matches->next_attribute - 1];
        matches->next_attribute = entry->next_entry;
        const sxml_arena_node *attribute = sxml_arena_tree_get_node(arena, entry->attribute_number);
        if (sxml_byte_view_equals(attribute->content, matches->request.value)) {
            *element = sxml_node_reference_of_stored_node(
                (sxml_stored_node_request){.tree = tree, .node_number = attribute->parent});
            return true;
        }
    }
    return false;
}

bool sxml_arena_tree_next_attribute_match(sxml_arena_attribute_matches *matches,
                                          sxml_node_reference *element) {
    if (matches->local_entries != NULL) {
        return next_local_attribute(matches, element);
    }
    sxml_tree *tree = matches->request.parent.tree;
    const sxml_arena_tree *arena = sxml_arena_tree_from_state(tree->state);
    const uint32_t parent_number = matches->request.parent.node_index.index;
    const bool selects_descendants = matches->request.selects_descendants;
    while (matches->current_posting != matches->end_posting) {
        const uint32_t number = *matches->current_posting++;
        const sxml_arena_node *attribute = sxml_arena_tree_get_node(arena, number);
        if (attribute->node_name.index != matches->request.attribute_name.index ||
            !sxml_byte_view_equals(attribute->content, matches->request.value)) {
            continue;
        }
        const sxml_arena_node *owner = sxml_arena_tree_get_node(arena, attribute->parent);
        const bool matches_scope = selects_descendants ||
            (sxml_arena_node_has_flag(owner, SXML_ARENA_NODE_HAS_PARENT) && owner->parent == parent_number);
        if (owner->node_name.index == matches->request.element_name.index && matches_scope) {
            *element = sxml_node_reference_of_stored_node(
                (sxml_stored_node_request){.tree = tree, .node_number = attribute->parent});
            return true;
        }
    }
    return false;
}

const uint32_t *sxml_arena_tree_child_name_summary(const sxml_tree *tree) {
    const sxml_arena_attribute_index *index =
        tree->optimizations[SXML_TREE_OPTIMIZATION_ATTRIBUTE_INDEX];
    return index == NULL || index->bucket_count == 0
               ? NULL
               : index->offsets + index->bucket_count + 1;
}

static sxml_status sxml_arena_tree_get_in_scope_namespaces(
    void *state, sxml_node_index element,
    sxml_namespace_binding_view *namespace_bindings) {
    const sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    const sxml_arena_node *node =
        sxml_arena_tree_get_node(arena_tree, element.index);
    if (node->node_kind != SXML_NODE_KIND_ELEMENT) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *namespace_bindings = node->namespace_bindings;
    return SXML_STATUS_OK;
}

static sxml_status sxml_arena_tree_get_node_location(
    void *state, sxml_node_index node_index, sxml_source_location *location) {
    const sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    if (!arena_tree->configuration.keeps_locations) {
        *location = (sxml_source_location){
            .source_name = {.bytes = NULL, .byte_count = 0},
            .line_number = 0,
            .column_number = 0,
            .byte_offset = 0};
        return SXML_STATUS_OK;
    }
    *location = *sxml_arena_tree_get_location(arena_tree, node_index.index);
    return SXML_STATUS_OK;
}

static sxml_status sxml_arena_tree_find_unparsed_entity(
    void *state, sxml_unparsed_entity *entity) {
    const sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    for (const sxml_arena_unparsed_entity *candidate =
             arena_tree->newest_entity;
         candidate != NULL; candidate = candidate->next_entity) {
        if (sxml_byte_view_equals(candidate->entity.entity_name,
                                  entity->entity_name)) {
            *entity = candidate->entity;
            return SXML_STATUS_OK;
        }
    }
    return SXML_STATUS_INDEX_OUT_OF_RANGE;
}

/* The list is newest first, so declaration order counts from its end. */
static sxml_status sxml_arena_tree_get_unparsed_entity(void *state, size_t entity_number,
                                                       sxml_unparsed_entity *entity) {
    const sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    if (entity_number >= arena_tree->entity_count) {
        return SXML_STATUS_INDEX_OUT_OF_RANGE;
    }
    const sxml_arena_unparsed_entity *candidate = arena_tree->newest_entity;
    for (size_t skipped = arena_tree->entity_count - 1 - entity_number; skipped > 0;
         skipped -= 1) {
        candidate = candidate->next_entity;
    }
    *entity = candidate->entity;
    return SXML_STATUS_OK;
}

static sxml_status sxml_arena_tree_get_entity_base_uri(void *state, sxml_node_index element,
                                                       sxml_byte_view *base_uri) {
    const sxml_arena_tree *arena_tree = sxml_arena_tree_from_state(state);
    *base_uri = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    for (const sxml_arena_entity_base_uri *candidate = arena_tree->newest_base_uri;
         candidate != NULL; candidate = candidate->next_base_uri) {
        if (candidate->node_number == element.index) {
            *base_uri = candidate->base_uri;
            break;
        }
    }
    return SXML_STATUS_OK;
}

static const sxml_tree_operations sxml_arena_tree_operations = {
    .describe_tree = sxml_arena_tree_describe_tree,
    .describe_node = sxml_arena_tree_describe_node,
    .get_node_content = sxml_arena_tree_get_node_content,
    .get_in_scope_namespaces = sxml_arena_tree_get_in_scope_namespaces,
    .get_typed_value = NULL,
    .get_location = sxml_arena_tree_get_node_location,
    .find_unparsed_entity = sxml_arena_tree_find_unparsed_entity,
    .find_element_by_id = NULL,
    .get_unparsed_entity = sxml_arena_tree_get_unparsed_entity,
    .get_entity_base_uri = sxml_arena_tree_get_entity_base_uri,
};

/* ---------------------------------------------------------- Finishing */

static void sxml_arena_tree_release_operation(void *state, sxml_tree *tree) {
    (void)tree;
    sxml_arena_tree_destroy(sxml_arena_tree_from_state(state));
}

static const sxml_tree_owner_operations sxml_arena_tree_owner_operations = {
    .release = sxml_arena_tree_release_operation,
};

sxml_status sxml_arena_tree_finish(sxml_arena_tree *arena_tree,
                                   sxml_tree **tree) {
    if (arena_tree->phase == SXML_ARENA_TREE_PHASE_TOP_TEXT) {
        sxml_status status = sxml_arena_tree_flush_text(arena_tree);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (arena_tree->node_count == 0) {
            /* Only empty text: a zero-length text node, which XDM allows
               for a text node without a parent (XDM 4.0, section 7.5.7.1;
               D163). */
            status = sxml_arena_tree_add_empty_text(arena_tree);
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        arena_tree->phase = SXML_ARENA_TREE_PHASE_COMPLETE;
    }
    if (arena_tree->phase != SXML_ARENA_TREE_PHASE_COMPLETE) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    /* A parentless element, attribute, text, comment or processing
       instruction takes the configured base URI; a document took its own
       from start_document (D98). */
    if (sxml_arena_tree_get_node(arena_tree, 0)->node_kind !=
            SXML_NODE_KIND_DOCUMENT &&
        arena_tree->base_uri.byte_count == 0 &&
        arena_tree->configuration.base_uri.byte_count > 0) {
        /* An allocation of its own, not the text store: the store's block
           would grow (doubling) for these bytes alone, which every small
           constructed tree would pay (D163). */
        void *memory = NULL;
        sxml_status status = sxml_arena_tree_allocate(
            arena_tree,
            (sxml_allocation_request){
                .byte_count = arena_tree->configuration.base_uri.byte_count, .alignment = 1},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        memcpy(memory, arena_tree->configuration.base_uri.bytes,
               arena_tree->configuration.base_uri.byte_count);
        arena_tree->base_uri = (sxml_byte_view){
            .bytes = memory, .byte_count = arena_tree->configuration.base_uri.byte_count};
    }
    bool is_self_destroying =
        arena_tree->configuration.is_destroyed_when_unreferenced;
    const sxml_tree_configuration tree_configuration = {
        .state = arena_tree,
        .operations = &sxml_arena_tree_operations,
        .item_heap = arena_tree->configuration.item_heap,
        .owner = {.state = is_self_destroying ? arena_tree : NULL,
                  .operations = is_self_destroying
                                    ? &sxml_arena_tree_owner_operations
                                    : NULL},
    };
    sxml_tree *new_tree = NULL;
    void *tree_memory = &arena_tree->tree_storage;
    sxml_status status = sxml_tree_initialize(
        (sxml_memory_view){.bytes = tree_memory,
                           .byte_count = sizeof(arena_tree->tree_storage)},
        &tree_configuration, &new_tree);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    new_tree->is_completed_arena = true;
    new_tree->optimization_allocator = arena_tree->configuration.allocator;
    arena_tree->tree = new_tree;
    arena_tree->phase = SXML_ARENA_TREE_PHASE_FINISHED;
    *tree = new_tree;
    return SXML_STATUS_OK;
}
