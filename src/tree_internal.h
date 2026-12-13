#pragma once

/*
 * The internal interface of the tree module (include/sxml/tree.h;
 * docs/DECISIONS.md D39, D40 and D67): the layout of sxml_tree, which the
 * arena tree embeds, and the helpers src/tree.c shares with the axes of
 * src/tree_axis.c.
 *
 * Files
 * -----
 * - src/tree.c: the tree wrapper (lifecycle, reference count, identifier),
 *   node accessors with namespace nodes, document order, and
 *   sxml_tree_builder_copy_node.
 * - src/tree_axis.c: the axis iterator (XPath 4.0, section 4.7.5).
 * - src/arena_tree.c: the built-in tree and its tree builder (D40).
 *
 * Thread safety: everything here follows D35: one thread per item heap.
 */
#include "sxml/tree.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Source CDATA boundaries are lexical metadata, outside the XDM node model.
   Offsets and lengths count normalized UTF-8 bytes in a text node. */
typedef struct sxml_cdata_section {
    size_t offset;
    size_t length;
} sxml_cdata_section;

typedef struct sxml_cdata_section_view {
    const sxml_cdata_section *sections;
    size_t count;
} sxml_cdata_section_view;

bool sxml_tree_builder_preserves_cdata(sxml_tree_builder builder);
SXML_NODISCARD sxml_status sxml_tree_builder_add_cdata_section(
    sxml_tree_builder builder, const sxml_text_event *event);
SXML_NODISCARD sxml_status sxml_node_get_cdata_sections(
    sxml_node_reference node, sxml_cdata_section_view *result);
size_t sxml_node_leading_empty_cdata_count(sxml_node_reference node);
size_t sxml_node_trailing_empty_cdata_count(sxml_node_reference parent);
SXML_NODISCARD sxml_status sxml_tree_builder_copy_text(
    sxml_tree_builder builder, sxml_node_reference node, sxml_text_event event);
SXML_NODISCARD sxml_status sxml_tree_builder_add_empty_cdata(
    sxml_tree_builder builder, size_t count);

/* The annotations whose typed value is derived from the string value. */
static inline bool sxml_type_annotation_is_untyped(sxml_type_identifier annotation) {
    return annotation.index == SXML_TYPE_NONE ||
           annotation.index == SXML_TYPE_XS_UNTYPED ||
           annotation.index == SXML_TYPE_XS_UNTYPED_ATOMIC;
}

/* Optional evaluator data on a completed arena tree. Each slot is a
   single allocator-owned block. It may borrow immutable tree data or
   hold node numbers, but must never retain the tree or any of its items. */
typedef enum sxml_tree_optimization_slot {
    SXML_TREE_OPTIMIZATION_ATTRIBUTE_INDEX,
    SXML_TREE_OPTIMIZATION_LOCAL_ATTRIBUTE_INDEX,
    SXML_TREE_OPTIMIZATION_LARGE_ATTRIBUTE_FIRST,
    SXML_TREE_OPTIMIZATION_LARGE_ATTRIBUTE_SECOND,
    SXML_TREE_OPTIMIZATION_PATH_CACHE,
    SXML_TREE_OPTIMIZATION_LARGE_PATH,
    SXML_TREE_OPTIMIZATION_ELEMENT_NAMES,
    SXML_TREE_OPTIMIZATION_ANCESTOR_NAMES,
    SXML_TREE_OPTIMIZATION_ANCESTOR_DEPTHS,
    SXML_TREE_OPTIMIZATION_DESCENDANT_RANK,
    SXML_TREE_OPTIMIZATION_ATTRIBUTE_IDS,
    SXML_TREE_OPTIMIZATION_STRING_VALUES,
    SXML_TREE_OPTIMIZATION_TEXT_MATCHES,
    SXML_TREE_OPTIMIZATION_INTEGER_ATTRIBUTE_FIRST,
    SXML_TREE_OPTIMIZATION_INTEGER_ATTRIBUTE_SECOND,
    SXML_TREE_OPTIMIZATION_CHILD_COUNTS,
    SXML_TREE_OPTIMIZATION_NAMED_CHILDREN_FIRST,
    SXML_TREE_OPTIMIZATION_NAMED_CHILDREN_SECOND,
    SXML_TREE_OPTIMIZATION_FILTERED_PATH,
    SXML_TREE_OPTIMIZATION_WITNESS_PREFIX,
    SXML_TREE_OPTIMIZATION_SIBLING_POSTINGS_FIRST,
    SXML_TREE_OPTIMIZATION_SIBLING_POSTINGS_SECOND,
    SXML_TREE_OPTIMIZATION_SIBLING_POSTINGS_THIRD,
    SXML_TREE_OPTIMIZATION_SLOT_COUNT,
} sxml_tree_optimization_slot;

/*
 * The tree wrapper. Its layout is internal; the arena tree places one inside
 * its own memory, sized by sxml_tree_memory_requirements.
 */
struct sxml_tree {
    /* The implementation, as configured. */
    void *state;
    const sxml_tree_operations *operations;
    sxml_item_heap *item_heap;
    sxml_tree_owner owner;
    sxml_tree_identifier identifier;
    /* From describe_tree at initialize: trees are immutable, so the node
       count and name pool never change. */
    uint32_t node_count;
    sxml_name_pool *name_pool;
    /* References, or SXML_TREE_IMMORTAL_REFERENCE_COUNT. */
    size_t reference_count;
    /* The allocator sxml_tree_create used; the null allocator for a tree
       placed by sxml_tree_initialize. */
    sxml_allocator owning_allocator;
    bool is_completed_arena;
    /* Set only on completed trees built by the raw XML parser. */
    bool has_untyped_xml_attributes;
    sxml_allocator optimization_allocator;
    void *optimizations[SXML_TREE_OPTIMIZATION_SLOT_COUNT];
};

/* Whether sxml_arena_tree_try_copy_element copied the element. */
typedef enum sxml_arena_copy_outcome {
    /* Nothing was copied; the caller copies through events. */
    SXML_ARENA_COPY_DECLINED,
    SXML_ARENA_COPY_DONE,
} sxml_arena_copy_outcome;

/* Relocates a compatible element span within the built-in tree storage. */
SXML_NODISCARD sxml_status sxml_arena_tree_try_copy_element(sxml_tree_builder builder,
    const sxml_copy_request *request, sxml_arena_copy_outcome *outcome);

/* Proves equality for untyped stored subtrees with identical structure
   and text. A zero return leaves the answer to the general evaluator. */
uint64_t sxml_arena_prove_equal_xml_content(sxml_node_pair pair, uint64_t maximum_nodes);

/* The reference count of an immortal tree: retain and release leave it
   unchanged (D33). */
#define SXML_TREE_IMMORTAL_REFERENCE_COUNT SIZE_MAX

/* The node count of tree, cached at initialize. */
static inline uint32_t sxml_tree_get_node_count(const sxml_tree *tree) {
    return tree->node_count;
}

/* A node index as a plain number; makes index arithmetic read better. */
static inline sxml_node_index sxml_node_index_from_number(uint32_t number) {
    return (sxml_node_index){.index = number};
}

/* The reference to a stored node (namespace number 0) of tree. */
typedef struct sxml_stored_node_request {
    sxml_tree *tree;
    uint32_t node_number;
} sxml_stored_node_request;

static inline sxml_node_reference sxml_node_reference_of_stored_node(
    sxml_stored_node_request request) {
    return (sxml_node_reference){
        .tree = request.tree,
        .node_index = sxml_node_index_from_number(request.node_number),
        .namespace_number = 0,
    };
}

/* A child or descendant selected by an indexed attribute comparison. */
typedef struct sxml_arena_attribute_lookup {
    sxml_node_reference parent;
    sxml_name_identifier element_name;
    sxml_name_identifier attribute_name;
    sxml_byte_view value;
    bool selects_descendants;
    /* A witness search can scan until its first result on a cold tree. */
    bool only_if_built;
} sxml_arena_attribute_lookup;

typedef struct sxml_arena_attribute_matches {
    sxml_arena_attribute_lookup request;
    uint32_t next_attribute;
    const uint32_t *current_posting;
    const uint32_t *end_posting;
    const struct sxml_local_attribute_entry *local_entries;
} sxml_arena_attribute_matches;

/* False when ordinary evaluation should run. When available, matches
   are in document order and remain valid while the tree remains live. */
bool sxml_arena_tree_lookup_attribute(const sxml_arena_attribute_lookup *request,
                                      sxml_arena_attribute_matches *matches);
bool sxml_arena_tree_next_attribute_match(sxml_arena_attribute_matches *matches,
                                          sxml_node_reference *element);
const uint32_t *sxml_arena_tree_child_name_summary(const sxml_tree *tree);

static inline uint32_t sxml_arena_name_summary_bit(sxml_name_identifier name) {
    return UINT32_C(1) << (name.index % 32);
}

/* Narrow exact-name axes for stored nodes in a completed arena. */
typedef struct sxml_named_axis_cursor {
    sxml_tree *tree;
    sxml_name_identifier name;
    uint32_t next;
    uint32_t attributes_left;
    bool is_attribute;
} sxml_named_axis_cursor;

/* An exact-name step from a stored node: the axis, and the name, zero for
   any element or attribute. */
typedef struct sxml_named_axis_step {
    sxml_axis axis;
    sxml_name_identifier name;
} sxml_named_axis_step;

/* Starts a child or attribute walk (step.axis ATTRIBUTE, else child). */
void sxml_arena_named_axis_start(sxml_node_reference origin, sxml_named_axis_step step,
                                 sxml_named_axis_cursor *cursor);
bool sxml_arena_named_axis_next(sxml_named_axis_cursor *cursor, sxml_node_reference *node);
bool sxml_arena_named_axis_next_counted(sxml_named_axis_cursor *cursor, sxml_node_reference *node,
                                        uint64_t *examined);

/* Exact name tests, on a forward child, attribute or descendant axis. */
bool sxml_arena_last_named_node(sxml_node_reference origin, sxml_named_axis_step step,
                               sxml_node_reference *result);

typedef struct sxml_named_descendant_cursor {
    sxml_tree *tree;
    sxml_name_identifier name;
    uint32_t next;
    uint32_t last;
} sxml_named_descendant_cursor;

/* step.axis is DESCENDANT, or DESCENDANT_OR_SELF to include origin. */
sxml_named_descendant_cursor sxml_arena_named_descendants_start(
    sxml_node_reference origin, sxml_named_axis_step step);
bool sxml_arena_named_descendants_next(sxml_named_descendant_cursor *cursor, uint32_t *number);

typedef struct sxml_node_number_view {
    const uint32_t *numbers;
    size_t count;
} sxml_node_number_view;

/* Returns a tree-owned exact-name child posting list on repeated demand.
   Only completed arenas and broad element scopes use this index. */
bool sxml_arena_find_named_children(sxml_node_reference parent, sxml_name_identifier name,
                                    sxml_node_number_view *matches);

/* Returns a tree-owned range of element numbers when an index is available.
   The caller may report examined work from an unindexed scan. */
bool sxml_arena_find_named_descendants(sxml_named_descendant_cursor cursor,
                                      sxml_node_number_view *matches);
void sxml_arena_record_descendant_scan(sxml_tree *tree, uint32_t examined);

typedef struct sxml_axis_count_request {
    sxml_node_reference origin;
    /* Zero matches every element. */
    sxml_name_identifier name;
    bool includes_self;
    bool matches_nodes;
} sxml_axis_count_request;

/* Count matching nodes along the parent chain of a stored XML node. */
uint32_t sxml_arena_count_ancestors(sxml_axis_count_request request, uint64_t *examined);

/* Counts matching nodes in the preorder interval below an origin. */
uint32_t sxml_arena_count_descendants(sxml_axis_count_request request, uint64_t *examined);

/* Counts the preceding/following axes of a stored XML node. */
uint32_t sxml_arena_count_document_order_axis(sxml_axis_count_request request, sxml_axis axis,
                                             uint64_t *examined);

/* Counts matching children or siblings of an XML node. */
typedef struct sxml_named_child_count {
    sxml_name_identifier name;
    uint32_t count;
} sxml_named_child_count;

/* Counts up to 32 named element tests using one sibling walk for misses. */
uint64_t sxml_arena_count_named_children(sxml_node_reference parent,
                                         sxml_named_child_count *counts, size_t count);

uint32_t sxml_arena_count_children_or_siblings(sxml_axis_count_request request, sxml_axis axis, uint64_t *examined);

/* Counts all attributes, or the unique attribute with a nonzero name. */
uint32_t sxml_arena_count_attributes(sxml_axis_count_request request, uint64_t *examined);

typedef struct sxml_axis_span_count_request {
    sxml_tree *tree;
    sxml_node_number_view origins;
    sxml_axis axis;
    sxml_name_identifier name;
    bool matches_nodes;
} sxml_axis_span_count_request;

/* Counts a child or attribute axis across distinct origins in one arena. */
uint32_t sxml_arena_count_axis_span(const sxml_axis_span_count_request *request, uint64_t *examined);

typedef struct sxml_arena_id_lookup {
    sxml_byte_view token;
    uint64_t work_budget;
} sxml_arena_id_lookup;

typedef struct sxml_arena_id_match {
    sxml_node_index element;
    uint64_t examined;
    bool is_found;
} sxml_arena_id_match;

/* Finds the first element with a matching ID attribute. False lets the
   caller handle other tree backends and schema-typed ID elements. */
bool sxml_arena_lookup_attribute_id(sxml_tree *tree, const sxml_arena_id_lookup *lookup,
                                   sxml_arena_id_match *match);

/* Borrows the string value of an untyped attribute or flat element.
   Returns false if the ordinary XDM string-value rules are needed. */
bool sxml_arena_flat_untyped_text(sxml_node_reference node, sxml_byte_view *text);

/* A named attribute read row after row: offset_hint points at its last
   relative offset (in/out, zero at first), updated on each match. */
typedef struct sxml_attribute_probe {
    sxml_name_identifier name;
    uint32_t *offset_hint;
} sxml_attribute_probe;

/* Reads a named attribute, with its last relative offset as a hint.
   Each hit verifies the name and untyped annotation against this row. */
bool sxml_arena_flat_untyped_attribute(sxml_node_reference origin, sxml_attribute_probe probe,
                                       sxml_byte_view *text);

/* Reads the unique attribute with this expanded name at a stored element.
   Updates the offset hint on a match, or returns UINT32_MAX. */
uint32_t sxml_arena_find_named_attribute(sxml_node_reference origin, sxml_name_identifier name, uint32_t *hint);

/* Borrows lexical text for casting an untyped attribute or validated
   built-in integer attribute to xs:integer. */
bool sxml_arena_integer_attribute_text(sxml_node_reference origin, sxml_attribute_probe probe,
                                        sxml_byte_view *text);

typedef struct sxml_stored_child_attribute {
    uint32_t row;
    sxml_byte_view text;
    bool is_untyped;
} sxml_stored_child_attribute;

/* The attribute a child scan looks for, and its work: the scan stops once
   *examined (in/out) passes budget. */
typedef struct sxml_child_attribute_scan {
    sxml_attribute_probe attribute;
    uint64_t budget;
    uint64_t *examined;
} sxml_child_attribute_scan;

/* Advances a named child cursor to the next element having the attribute.
   Counts skipped siblings and returns the element number with its key. */
bool sxml_arena_next_child_attribute(sxml_named_axis_cursor *cursor, const sxml_child_attribute_scan *scan,
                                     sxml_stored_child_attribute *value);

/* Borrows a simple string value directly, or one indexed in preorder. */
bool sxml_arena_read_string_value(sxml_node_reference node, sxml_byte_view *text);
bool sxml_arena_read_string_length(sxml_node_reference node, size_t *length);
enum { SXML_ARENA_TEXT_NEEDLE_CAPACITY = 64 };

/* The answer of an arena shortcut to a yes-or-no question. */
typedef enum sxml_arena_answer {
    /* The shortcut does not apply; the general rules must answer. */
    SXML_ARENA_ANSWER_UNDECIDED,
    SXML_ARENA_ANSWER_NO,
    SXML_ARENA_ANSWER_YES,
} sxml_arena_answer;

/* Whether the string value of node contains needle. */
sxml_arena_answer sxml_arena_read_string_contains(sxml_node_reference node, sxml_byte_view needle);

/* Tests kind and exact name from the arena record. Undecided if the
   reference or test needs the full node matcher. */
sxml_arena_answer sxml_arena_test_simple_node(sxml_node_reference node, const sxml_node_test *test);

/* ------------------------------------------------------------ Axis walks */

/*
 * An axis walk (glossary `axis_walk`, D224): the nodes of one axis from an
 * origin, as sxml_axis_iterator gives them, each handed out with its
 * description, so a caller that tests nodes describes each node once.
 * The child, following-sibling, descendant, descendant-or-self,
 * attribute, self and parent axes are walked from the descriptions
 * themselves (one description per node, D39's index order); the other
 * axes run an sxml_axis_iterator and describe the nodes it gives. A plain
 * value: copy it freely, it holds no memory.
 */
typedef struct sxml_axis_walk {
    sxml_node_reference origin;
    sxml_axis axis;
    /* The generic axes. */
    bool is_iterator_walk;
    sxml_axis_iterator iterator;
    /* The walked axes: the node to hand out next, if any. */
    bool has_next_node;
    sxml_node_reference next_node;
    /* The descendant axes: the last node number of the walk. */
    uint32_t last_number;
} sxml_axis_walk;

/* A node of an axis walk and its description. */
typedef struct sxml_described_node {
    bool has_node;
    sxml_node_reference node;
    sxml_node_description description;
} sxml_described_node;

/*
 * Starts a walk over request.axis from request.origin. Returns
 * SXML_STATUS_INVALID_ARGUMENT for a request sxml_axis_iterator_start
 * refuses, and the failures of sxml_node_describe.
 */
SXML_NODISCARD sxml_status sxml_axis_walk_start(sxml_axis_request request,
                                                sxml_axis_walk *walk);

/*
 * Moves walk (in/out) to the next node of its axis and writes it with its
 * description to *node, or sets node->has_node false at the end. Returns
 * the failures of the tree implementation; on failure walk is untouched
 * and *node is unspecified.
 */
SXML_NODISCARD sxml_status sxml_axis_walk_next(sxml_axis_walk *walk,
                                               sxml_described_node *node);
