#pragma once

/*
 * The internal interface of the XDM value model (include/sxml/xdm.h;
 * docs/DECISIONS.md D33 to D38, D41 and D60): how items and sequences are
 * laid out, what a cell is, how cells are allocated, counted and freed, and
 * the atomic-item helpers the operators, casting and the function library
 * build on.
 *
 * Files
 * -----
 * - src/xdm.c: the item heap, cells, the generic item functions, the
 *   raised error, vector sequences, the sequence read interface (count,
 *   get item, iterator), the sequence builder.
 * - src/xdm_atomic.c: atomic items (make, datum, atomic-equal, hash,
 *   compare) and the helpers declared at the end of this header.
 * - Later modules add a cell class each, in their own file, without
 *   editing these: integer ranges, concatenations and lazy sequences
 *   (src/xdm_sequence.c), maps and records (src/xdm_map.c), arrays
 *   (src/xdm_array.c), function items (src/xdm_function.c), JNodes
 *   (src/xdm_json_node.c). sxml_item_release reaches their code through
 *   the cell class pointer in every cell, never through a symbol, so
 *   src/xdm.c does not depend on files that come later.
 *
 * Item layout
 * -----------
 * sxml_item (16 bytes, D34) is read through these fields:
 *
 * - representation: an sxml_item_representation below. 0 is "not an item";
 *   as the content of an sxml_sequence it is the empty sequence, so a
 *   zero-initialized sequence is empty.
 * - flags: for atomic items, the index of the primitive type
 *   (SXML_TYPE_XS_DECIMAL for every integer type, SXML_TYPE_XS_STRING for
 *   xs:token, ...), which is a built-in type below 256, so the type family
 *   of any atomic item is known without the type registry. 0 for every
 *   other representation.
 * - namespace_number: of a node item (sxml_node_reference); for an
 *   xs:QName or xs:NOTATION item, unused (0).
 * - type_or_node_index: the type annotation (an sxml_type_identifier
 *   index) of an atomic item, map, record, array or function item; the node
 *   index of a node item; 0 (SXML_TYPE_NONE) for a JNode and for sequence
 *   cells.
 * - payload: the inline value or the cell, by representation:
 *
 *     BOOLEAN        payload.integer 0 or 1
 *     INTEGER        payload.integer (any integer type that fits int64_t)
 *     FLOAT          payload.float_number (other bytes of payload are 0)
 *     DOUBLE         payload.double_number
 *     QNAME          payload.bits: name identifier in the low 32 bits,
 *                    namespace prefix identifier in the high 32 bits
 *     NODE           payload.tree; node index and namespace number above
 *     every *_CELL   payload.cell, a pointer to an sxml_cell
 *
 * An sxml_sequence holds one sxml_item, its content: representation 0 for
 * the empty sequence, an item representation for a singleton sequence (an
 * item is a singleton sequence, XDM 4.0, section 3.2), or one of the
 * sequence cell representations.
 *
 * Cells
 * -----
 * A cell is a block from the item heap that starts with an sxml_cell header:
 * its cell class (static const operations), its heap, its byte count and
 * its reference count. A module defines its cell as a struct whose first
 * member is the header ("sxml_cell cell;") and converts between the two
 * pointers. Cells are immutable once made, except for caches that do not
 * change the value (a map's lazily built index, a lazy sequence's items).
 *
 * Releasing a cell's last reference does not recurse on the C stack: the
 * cell is put on the heap's pending list, and the outermost release frees
 * pending cells one by one, calling release_contents, which may release
 * more cells onto the list. Arbitrarily deep values (an array nested 10^6
 * deep) are freed in constant stack depth.
 *
 * Ownership and counting rules are those of xdm.h (D33). A test checks for
 * leaks with sxml_item_heap_read_counts: live_cell_count and
 * live_byte_count count every cell and every byte the heap hands out
 * (side tables of cells, decimal coefficients, the raised error).
 *
 * Thread safety: everything here follows D35: one thread per heap.
 */
#include "decimal_internal.h"
#include "sxml/xdm.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ----------------------------------------------------- Representations */

/*
 * The value of sxml_item.representation. Item representations are below
 * SXML_ITEM_REPRESENTATION_FIRST_SEQUENCE_CELL; sequence cells (which are
 * only ever the content of an sxml_sequence, never an item) are at or above
 * it. Values are internal and may change; the layout of sxml_item may not.
 */
typedef enum sxml_item_representation {
    /* Not an item. As sequence content: the empty sequence. */
    SXML_ITEM_REPRESENTATION_NONE = 0,
    /* Inline atomic items. */
    SXML_ITEM_REPRESENTATION_BOOLEAN = 1,
    SXML_ITEM_REPRESENTATION_INTEGER = 2,
    SXML_ITEM_REPRESENTATION_FLOAT = 3,
    SXML_ITEM_REPRESENTATION_DOUBLE = 4,
    SXML_ITEM_REPRESENTATION_QNAME = 5,
    /* An atomic item in a cell of src/xdm_atomic.c: strings, decimals,
       integers beyond int64_t, date/time values, durations, binary. */
    SXML_ITEM_REPRESENTATION_ATOMIC_CELL = 6,
    /* An XNode, inline: retains its tree. */
    SXML_ITEM_REPRESENTATION_NODE = 7,
    /* Non-atomic items in cells. */
    SXML_ITEM_REPRESENTATION_JSON_NODE_CELL = 8,
    SXML_ITEM_REPRESENTATION_FUNCTION_CELL = 9,
    /* A map or a record (type_or_node_index tells which). */
    SXML_ITEM_REPRESENTATION_MAP_CELL = 10,
    SXML_ITEM_REPRESENTATION_ARRAY_CELL = 11,

    /* Sequence cells. */
    SXML_ITEM_REPRESENTATION_FIRST_SEQUENCE_CELL = 64,
    SXML_ITEM_REPRESENTATION_VECTOR_CELL = 64,
    SXML_ITEM_REPRESENTATION_INTEGER_RANGE_CELL = 65,
    SXML_ITEM_REPRESENTATION_CONCATENATION_CELL = 66,
    SXML_ITEM_REPRESENTATION_LAZY_CELL = 67,
} sxml_item_representation;

/* The representation of item. */
static inline sxml_item_representation sxml_item_get_representation(
    sxml_item item) {
    return (sxml_item_representation)item.representation;
}

/* True when item's payload is a cell (items and sequence cells alike). */
static inline bool sxml_item_has_cell(sxml_item item) {
    switch (sxml_item_get_representation(item)) {
    case SXML_ITEM_REPRESENTATION_ATOMIC_CELL:
    case SXML_ITEM_REPRESENTATION_JSON_NODE_CELL:
    case SXML_ITEM_REPRESENTATION_FUNCTION_CELL:
    case SXML_ITEM_REPRESENTATION_MAP_CELL:
    case SXML_ITEM_REPRESENTATION_ARRAY_CELL:
    case SXML_ITEM_REPRESENTATION_VECTOR_CELL:
    case SXML_ITEM_REPRESENTATION_INTEGER_RANGE_CELL:
    case SXML_ITEM_REPRESENTATION_CONCATENATION_CELL:
    case SXML_ITEM_REPRESENTATION_LAZY_CELL:
        return true;
    case SXML_ITEM_REPRESENTATION_NONE:
    case SXML_ITEM_REPRESENTATION_BOOLEAN:
    case SXML_ITEM_REPRESENTATION_INTEGER:
    case SXML_ITEM_REPRESENTATION_FLOAT:
    case SXML_ITEM_REPRESENTATION_DOUBLE:
    case SXML_ITEM_REPRESENTATION_QNAME:
    case SXML_ITEM_REPRESENTATION_NODE:
        return false;
    }
    return false;
}

/* True for the representations of atomic items, inline or in a cell. */
static inline bool sxml_item_is_atomic(sxml_item item) {
    return item.representation >= SXML_ITEM_REPRESENTATION_BOOLEAN &&
           item.representation <= SXML_ITEM_REPRESENTATION_ATOMIC_CELL;
}

/* ------------------------------------------------------------------ Cells */

typedef struct sxml_cell sxml_cell;

/*
 * What a sequence cell answers: the read interface of xdm.h, which
 * src/xdm.c dispatches to for the representations it does not store
 * itself. Every operation may assume its arguments were checked (the
 * sequence has this cell; the iterator belongs to it). error_record may be
 * NULL; a failing operation leaves its outputs untouched (D20).
 */
typedef struct sxml_sequence_cell_operations {
    /* The sequence representation reported by
       sxml_sequence_get_representation. */
    sxml_sequence_representation sequence_representation;
    /* Writes the number of items (sxml_sequence_count). */
    sxml_status (*count)(sxml_cell *cell, sxml_error_record *error_record,
                         uint64_t *item_count);
    /* Writes the item at request.item_index, borrowed from the cell, or
       returns SXML_STATUS_INDEX_OUT_OF_RANGE (sxml_sequence_get_item). */
    sxml_status (*get_item)(sxml_cell *cell, sxml_item_request request,
                            sxml_item *item);
    /* Advances iterator (in/out; iterator->sequence holds this cell) and
       writes the next item, borrowed, or has_item false at the end
       (sxml_sequence_iterator_next). The iterator fields next_item_index,
       part_index and next_index_in_part are the class's to use; they start
       at 0. */
    sxml_status (*next)(sxml_sequence_iterator *iterator,
                        sxml_error_record *error_record,
                        sxml_iteration_step *step);
} sxml_sequence_cell_operations;

/*
 * The static const description of one kind of cell. One per kind, defined
 * by the module that makes such cells.
 */
typedef struct sxml_cell_class {
    /* For diagnostics and tests, such as "vector". */
    sxml_byte_view class_name;
    /* Releases what the cell holds: references to other cells and trees
       (with sxml_item_release, sxml_sequence_release), decimals, generator
       or function body state, side tables (sxml_item_heap_release_bytes).
       Must not free the cell itself: the heap does that after this
       returns. Runs once, when the last reference is released. NULL when
       the cell holds nothing. */
    void (*release_contents)(sxml_cell *cell);
    /* For sequence cells, the read interface; NULL for item cells. */
    const sxml_sequence_cell_operations *sequence_operations;
} sxml_cell_class;

/*
 * The header at the start of every cell. Filled by
 * sxml_item_heap_allocate_cell; modules read it but change only through
 * the functions below.
 */
struct sxml_cell {
    const sxml_cell_class *cell_class;
    /* The heap that allocated the cell; NULL for an immortal cell in
       static data. */
    sxml_item_heap *item_heap;
    /* The size of the whole cell, header included, as allocated. */
    size_t byte_count;
    union {
        /* While the cell is live: its references, or
           SXML_CELL_IMMORTAL_REFERENCE_COUNT. */
        size_t reference_count;
        /* After the last release, while the cell waits on the heap's
           pending list. */
        sxml_cell *next_pending_cell;
    } state;
};

/*
 * The reference count of an immortal cell: retain and release leave it
 * unchanged (D33). A count that reaches it by retains becomes immortal.
 */
#define SXML_CELL_IMMORTAL_REFERENCE_COUNT SIZE_MAX

/* A cell to allocate. */
typedef struct sxml_cell_request {
    const sxml_cell_class *cell_class;
    /* The whole cell, header included: at least sizeof(sxml_cell). */
    size_t byte_count;
    /* A power of two, at least alignof(sxml_cell). */
    size_t alignment;
} sxml_cell_request;

/*
 * Allocates a cell of request->byte_count bytes, fills its header (class,
 * heap, byte count, reference count 1) and writes it to *cell. The bytes
 * after the header are uninitialized. The cell counts in live_cell_count
 * and live_byte_count until it is freed.
 *
 * Returns SXML_STATUS_INVALID_ARGUMENT for a request smaller than the
 * header or with an invalid alignment, SXML_STATUS_LIMIT_EXCEEDED when the
 * heap's maximum_byte_count would be passed, and the allocator's failures.
 */
SXML_NODISCARD sxml_status sxml_item_heap_allocate_cell(
    sxml_item_heap *item_heap, const sxml_cell_request *request,
    sxml_cell **cell);

/*
 * Frees a cell that was allocated and never handed out, without calling
 * release_contents: for the failure path of a make function that fails
 * after allocating its cell and before filling it.
 */
void sxml_item_heap_discard_cell(sxml_cell *cell);

/* Adds a reference to cell. Does nothing to an immortal cell. */
void sxml_cell_retain(sxml_cell *cell);

/*
 * Drops a reference to cell; at 0 the cell's release_contents runs and the
 * cell is freed, iteratively (see "Cells" above). Does nothing to an
 * immortal cell.
 */
void sxml_cell_release(sxml_cell *cell);

/* The cell of an item or sequence content whose representation has one. */
static inline sxml_cell *sxml_item_get_cell(sxml_item item) {
    return (sxml_cell *)item.payload.cell;
}

/* The heap of a cell; NULL for an immortal static cell. */
static inline sxml_item_heap *sxml_cell_get_item_heap(const sxml_cell *cell) {
    return cell->item_heap;
}

/* An item whose payload is cell. Takes over the caller's reference. */
typedef struct sxml_cell_item_request {
    sxml_item_representation representation;
    /* The type annotation (SXML_TYPE_NONE for JNodes). */
    sxml_type_identifier type_annotation;
    /* For atomic cells: the primitive type (flags); otherwise
       SXML_TYPE_NONE. */
    sxml_type_identifier primitive_type;
    sxml_cell *cell;
} sxml_cell_item_request;

/* The item for request->cell; it owns the reference the cell came with. */
static inline sxml_item sxml_item_from_cell(
    const sxml_cell_item_request *request) {
    sxml_item item = {
        .representation = (uint8_t)request->representation,
        .flags = (uint8_t)request->primitive_type.index,
        .namespace_number = 0,
        .type_or_node_index = request->type_annotation.index,
        .payload = {.bits = 0},
    };
    item.payload.cell = request->cell;
    return item;
}

/*
 * The sequence whose content is a sequence cell (representation at or above
 * SXML_ITEM_REPRESENTATION_FIRST_SEQUENCE_CELL). Takes over the caller's
 * reference to cell.
 */
static inline sxml_sequence sxml_sequence_from_cell(
    sxml_item_representation representation, sxml_cell *cell) {
    sxml_sequence sequence = {
        .content = {.representation = (uint8_t)representation,
                    .flags = 0,
                    .namespace_number = 0,
                    .type_or_node_index = 0,
                    .payload = {.bits = 0}},
    };
    sequence.content.payload.cell = cell;
    return sequence;
}

typedef struct sxml_stored_node_span {
    sxml_tree *tree;
    const uint32_t *numbers;
    size_t count;
    /* A nonzero name and a kind other than ANY certify the name and kind,
       respectively, of every node in the span. */
    sxml_name_identifier common_name;
    sxml_node_kind common_kind;
    bool is_document_ordered;
} sxml_stored_node_span;

/* Copies stored node numbers of one XML tree. The order flag certifies
   strictly increasing numbers, so neither sort nor deduplication is needed. */
SXML_NODISCARD sxml_status sxml_sequence_make_stored_node_vector(
    sxml_item_heap *heap, sxml_stored_node_span nodes, sxml_sequence *sequence);

/* A vector over an immutable, document-ordered range owned by tree. */
SXML_NODISCARD sxml_status sxml_sequence_view_stored_nodes(
    sxml_item_heap *heap, sxml_stored_node_span nodes, sxml_sequence *sequence);
bool sxml_sequence_is_ordered_stored_node_view(sxml_sequence sequence);

/* Reads available cardinality without forcing any producer. */
bool sxml_sequence_read_stored_count(sxml_sequence sequence, uint64_t *count);
bool sxml_sequence_read_stored_node_span(sxml_sequence sequence, sxml_stored_node_span *nodes);

/* Borrows a flat array's members or the contiguous part named by a run. */
bool sxml_array_read_flat_members(sxml_item array, sxml_sequence_view *members);

/* Returns an owned concatenation of two borrowed arrays, sharing members. */
SXML_NODISCARD sxml_status sxml_array_join_pair(sxml_item_heap *heap, sxml_item_pair arrays, sxml_item *result);

/* Makes an array with each stored item as a member. A zero item means the
   input requires enumeration through the ordinary constructor. */
SXML_NODISCARD sxml_status sxml_array_make_stored_items(sxml_item_heap *heap, sxml_sequence values,
                                                       sxml_item *result);

typedef struct sxml_array_item_span {
    sxml_sequence input;
    size_t first_index;
    size_t member_count;
} sxml_array_item_span;

/* Borrows a single run of stored singleton members, with no nested arrays. */
bool sxml_array_read_item_span(sxml_item array, sxml_array_item_span *span);

typedef struct sxml_array_piece {
    /* A run of ordinary members, or a run with one item per member. */
    const sxml_sequence *members;
    sxml_array_item_span items;
} sxml_array_piece;

/* Borrows the remainder of the leaf containing member_index. */
bool sxml_array_read_piece(sxml_item array, size_t member_index, sxml_array_piece *piece);

/* Joins stored sequences when flat concatenation would repeatedly copy
   a long part list. An empty result means the caller should use its
   usual concatenation, including for deferred inputs. */
SXML_NODISCARD sxml_status sxml_sequence_join_stored_pair(sxml_item_heap *heap, sxml_sequence_view pair,
                                                        sxml_sequence *result);

typedef struct sxml_atomic_vector {
    /* Exactly one storage pointer is set. */
    const sxml_item *items;
    const int64_t *packed_integers;
    const double *packed_doubles;
    size_t count;
    /* xs:anyAtomicType when the annotations differ. */
    sxml_type_identifier common_type;
    /* Zero when representations differ. */
    uint8_t common_representation;
    bool all_inline_integers;
} sxml_atomic_vector;

/* Requires all_inline_integers and an index within count. */
static inline int64_t sxml_atomic_vector_integer_at(sxml_atomic_vector vector, size_t index) {
    return vector.packed_integers != NULL ? vector.packed_integers[index]
                                         : vector.items[index].payload.integer;
}

/* Borrows a materialized atomic vector. The first request computes the
   type facts. No sequence producers are run. */
bool sxml_sequence_read_atomic_vector(sxml_sequence sequence, sxml_atomic_vector *vector);

typedef struct sxml_packed_double_output {
    sxml_sequence sequence;
    double *values;
} sxml_packed_double_output;

/* Allocates the owned sequence. Fill every value before reading it. */
SXML_NODISCARD sxml_status sxml_sequence_allocate_packed_doubles(sxml_item_heap *heap, size_t count,
                                                                 sxml_packed_double_output *output);

typedef struct sxml_concatenation_part {
    /* Never empty or a concatenation. */
    sxml_sequence sequence;
    /* Private prefix length, valid only for resolved parts. */
    uint64_t part_end;
} sxml_concatenation_part;

typedef struct sxml_concatenation_view {
    const sxml_concatenation_part *parts;
    size_t count;
} sxml_concatenation_view;

/* Borrows the concatenation's flat parts without reading their items. */
bool sxml_sequence_read_concatenation(sxml_sequence sequence, sxml_concatenation_view *view);

typedef struct sxml_packed_integer_output {
    sxml_sequence sequence;
    int64_t *values;
} sxml_packed_integer_output;

/* Allocates an owned sequence and writable storage for count >= 2 inline
   xs:integer values. The caller fills every value before publishing it. */
SXML_NODISCARD sxml_status sxml_sequence_allocate_packed_integers(
    sxml_item_heap *heap, size_t count, sxml_packed_integer_output *output);

/* Reads the inclusive bounds of a stored range, in ascending order. */
bool sxml_sequence_read_integer_range(sxml_sequence sequence, sxml_integer_range *range);

typedef struct sxml_integer_progression {
    int64_t first;
    int64_t step;
    uint64_t count;
} sxml_integer_progression;

typedef struct sxml_integer_formula {
    sxml_integer_progression numerator;
    /* Zero keeps the numerator. A positive divisor applies XPath mod. */
    int64_t modulus;
} sxml_integer_formula;

/* Requires a validated progression and an index within its count. */
static inline int64_t sxml_integer_progression_at(sxml_integer_progression values, uint64_t index) {
    const uint64_t bits = (uint64_t)values.first + index * (uint64_t)values.step;
    return bits <= (uint64_t)INT64_MAX ? (int64_t)bits : -(int64_t)(UINT64_MAX - bits) - 1;
}

static inline int64_t sxml_integer_formula_at(sxml_integer_formula formula, uint64_t index) {
    const int64_t value = sxml_integer_progression_at(formula.numerator, index);
    return formula.modulus == 0 ? value : value % formula.modulus;
}

/* Length of the first run on one side of zero. Zero is nonnegative. */
uint64_t sxml_integer_progression_sign_prefix(sxml_integer_progression values);

typedef struct sxml_index_progression {
    uint64_t start;
    uint64_t count;
    uint64_t stride;
} sxml_index_progression;

/* Positions equal to target in a validated integer formula, from zero.
   False means the modulus or cardinality is outside the exact solver. */
bool sxml_integer_formula_find(sxml_integer_formula formula, int64_t target, sxml_index_progression *matches);

/* A modular progression's cycle length for a positive divisor. */
uint64_t sxml_integer_modular_period(int64_t step, uint64_t modulus);

typedef struct sxml_integer_modular_total {
    int64_t total;
    int64_t count;
} sxml_integer_modular_total;

/* Bounded exact reductions on a validated integer formula. */
bool sxml_integer_modular_sum(sxml_integer_formula formula, sxml_integer_modular_total *sum);
bool sxml_integer_formula_largest(sxml_integer_formula formula, int64_t *best);
bool sxml_integer_formula_smallest(sxml_integer_formula formula, int64_t *best);

/* Reads an integer vector stored as a progression with a non-unit step. */
bool sxml_sequence_read_integer_progression(sxml_sequence sequence, sxml_integer_progression *values);
SXML_NODISCARD sxml_status sxml_sequence_make_integer_progression(
    sxml_item_heap *heap, sxml_integer_progression values, sxml_sequence *sequence);
bool sxml_sequence_read_integer_formula(sxml_sequence sequence, sxml_integer_formula *formula);
/* Also recognizes ascending and descending unit ranges. */
bool sxml_sequence_read_counted_integer_formula(sxml_sequence sequence, sxml_integer_formula *formula);
SXML_NODISCARD sxml_status sxml_sequence_make_integer_formula(
    sxml_item_heap *heap, sxml_integer_formula formula, sxml_sequence *sequence);

/*
 * Makes the sequence of items (the empty sequence, the item itself or a
 * vector), taking over the caller's reference to each item on success
 * instead of retaining them, so a caller that owns its items saves a
 * retain and a release per item; on failure the references stay the
 * caller's. The array itself stays the caller's.
 */
SXML_NODISCARD sxml_status sxml_sequence_make_vector_taking(
    sxml_item_heap *item_heap, sxml_item_view items, sxml_sequence *sequence);

/* Consecutive items of a sequence: those from first_index (from 0) up to,
   not including, end_index, or to the end; items past the end are not
   there. */
typedef struct sxml_item_span {
    sxml_sequence input;
    uint64_t first_index;
    bool has_end;
    uint64_t end_index;
    /* Receives a lazy input's error; may be NULL. */
    sxml_error_record *error_record;
} sxml_item_span;

/*
 * Makes the sequence of span's items and writes it, owned, to *sequence,
 * in O(1) for a stored input: a range stays a range, a vector or a
 * sequence slice gives a sequence slice that shares the items of its
 * slice base (src/xdm_sequence.c says when a short one is copied
 * instead). A stored concatenation shares its whole parts and slices the
 * boundary parts. Deferred input is read item by item as far as the span
 * reaches.
 *
 * Returns the input's failures (a lazy input's error) and the heap's.
 */
SXML_NODISCARD sxml_status sxml_sequence_make_slice(sxml_item_heap *item_heap,
                                                    const sxml_item_span *span,
                                                    sxml_sequence *sequence);

/* The slice base of a sequence slice (a vector holding every item of the
   slice); any other sequence itself. Borrowed from sequence. */
sxml_sequence sxml_sequence_get_slice_base(sxml_sequence sequence);
/* Borrows the base and bounds of an existing vector slice. */
bool sxml_sequence_read_slice_span(sxml_sequence sequence, sxml_item_span *span);

/* -------------------------------------------------------------- JNodes */

/*
 * Makes the JNode J that the item axis selects from a JNode origin G whose
 * ·jvalue· is a single item (XPath 4.0, section 4.7.5.1, "the item axis"):
 * ·jkey· 1, ·jvalue· ·jvalue·(G), ·jparent· G, and J is not a child of G.
 * It is written, owned, to *json_node. Its child_index is G's child count,
 * one past G's children, so J is the same node each time it is made, sorts
 * directly after G in document order (with its subtree), before G's
 * children, and has no siblings (src/evaluator_path.c, fn:siblings). Returns SXML_STATUS_INVALID_ARGUMENT
 * when origin is not a JNode, and the heap's failures.
 */
SXML_NODISCARD sxml_status sxml_json_node_make_item_node(
    sxml_item_heap *item_heap, sxml_item origin, sxml_item *json_node);

/* A parentless JNode to make with a key (XSLT 4.0, 11.9.1.2: the copy
   of a JNode keeps its ·jkey·). Borrowed; the JNode retains them. */
typedef struct sxml_json_keyed_root {
    /* ·jkey·; a zero-initialized item for none, as for a root. */
    sxml_item json_key;
    sxml_sequence json_value;
} sxml_json_keyed_root;

/*
 * Makes a root JNode (no ·jparent·, a JTree of its own, as
 * sxml_json_node_make_root) whose ·jkey· is request.json_key, and writes
 * it, owned, to *json_node. Failures as for sxml_json_node_make_root.
 */
SXML_NODISCARD sxml_status sxml_json_node_make_keyed_root(
    sxml_item_heap *item_heap, sxml_json_keyed_root request, sxml_item *json_node);

/* --------------------------------------------------------- Heap memory */

/*
 * Memory a cell keeps beside itself (a map's hash index, a builder's item
 * array): allocated from the heap's allocator and counted in
 * live_byte_count (not live_cell_count) and against maximum_byte_count.
 * The owner releases it with the same byte count. Failures as for
 * sxml_item_heap_allocate_cell.
 */
SXML_NODISCARD sxml_status sxml_item_heap_allocate_bytes(
    sxml_item_heap *item_heap, sxml_allocation_request request,
    void **memory);

/* What sxml_item_heap_release_bytes gives back. */
typedef struct sxml_heap_bytes {
    void *memory;
    /* The byte_count it was allocated with. */
    size_t byte_count;
} sxml_heap_bytes;

/* Releases memory from sxml_item_heap_allocate_bytes. Does nothing for
   NULL memory. */
void sxml_item_heap_release_bytes(sxml_item_heap *item_heap,
                                  sxml_heap_bytes bytes);

/*
 * An allocator over the heap, for code that allocates through the
 * allocator interface without knowing sizes on release (libmpdec through
 * the decimal scope): each block carries a hidden header with its size, so
 * it is counted and limited like any heap memory. Valid as long as the
 * heap.
 */
sxml_allocator sxml_item_heap_as_allocator(sxml_item_heap *item_heap);

/*
 * The decimal configuration of the heap: sxml_item_heap_as_allocator, the
 * default maximum and division digit counts (D57). Operators and casting
 * compute decimals for this heap's items with it, so their coefficients
 * count against the heap.
 */
const sxml_decimal_configuration *sxml_item_heap_get_decimal_configuration(
    const sxml_item_heap *item_heap);

/* ---------------------------------------------------------- Static errors */

/*
 * An error with static text (D21): the code's local name in the err
 * namespace and a description, both with static storage duration.
 */
typedef struct sxml_static_error {
    /* SXML_STATUS_STATIC_ERROR, _DYNAMIC_ERROR or _TYPE_ERROR. */
    sxml_status error_status;
    /* Such as "XPTY0004". */
    sxml_byte_view code_local_name;
    sxml_byte_view description;
} sxml_static_error;

/*
 * Fills *error_record (which may be NULL) with error, code in the err
 * namespace (SXML_ERROR_NAMESPACE_URI, prefix "err"), no value and an
 * unknown location, and returns error->error_status, so a function can end
 * with "return sxml_error_record_report(...)".
 */
sxml_status sxml_error_record_report(sxml_error_record *error_record,
                                     const sxml_static_error *error);

/* --------------------------------------------------------- Atomic items */

/*
 * The primitive type of an atomic item (from its flags): for example
 * SXML_TYPE_XS_DECIMAL for an xs:short. SXML_TYPE_NONE when item is not
 * atomic.
 */
sxml_type_identifier sxml_atomic_item_get_primitive_type(sxml_item item);

/* True for atomic items of a numeric type: xs:decimal (and so every
   integer type), xs:float, xs:double. */
bool sxml_atomic_item_is_numeric(sxml_item item);

/*
 * The decimal of an xs:decimal item, or of an integer item beyond int64_t,
 * borrowed from its cell; NULL for every other item, inline integers
 * included (use sxml_decimal_from_integer on those).
 */
const sxml_decimal *sxml_atomic_item_get_decimal(sxml_item item);

/* A decimal that becomes an atomic item. */
typedef struct sxml_decimal_item_request {
    /* xs:decimal, xs:integer or a type derived from them. */
    sxml_type_identifier type;
    /* Taken on success: the item owns it and the caller must not finalize
       it. Left with the caller on failure. */
    sxml_decimal *decimal;
} sxml_decimal_item_request;

/*
 * Makes an atomic item from a computed decimal without converting it to
 * text and back (the operators and casting). An integer type with a value
 * that fits int64_t gives an inline item (and finalizes the decimal); a
 * value outside the type's range or a fraction for an integer type is
 * SXML_STATUS_INVALID_ARGUMENT. Writes the item, owned, to *item. Returns
 * the heap's failures.
 */
SXML_NODISCARD sxml_status sxml_atomic_item_make_taking_decimal(
    sxml_item_heap *item_heap, const sxml_decimal_item_request *request,
    sxml_item *item);

/*
 * A validated byte subrange of a string item (glossary `string_slice_cell`,
 * D339). byte_offset and byte_offset + byte_count must fall on UTF-8
 * codepoint boundaries within source's text; when has_codepoint_count is
 * false, the count is computed from the bytes (or taken directly as
 * byte_count when is_ascii is true).
 */
typedef struct sxml_string_slice_request {
    sxml_item source_item;
    sxml_string source_string;
    size_t byte_offset;
    size_t byte_count;
    bool has_codepoint_count;
    size_t codepoint_count;
    bool is_ascii;
} sxml_string_slice_request;

/*
 * Makes an xs:string item for a validated byte subrange of an existing
 * string item (D339): shares the root string cell when the slice is large
 * enough and retains at most 8x its own size, otherwise copies without
 * re-validating UTF-8. Writes the item, owned, to *item.
 */
SXML_NODISCARD sxml_status sxml_atomic_item_make_string_slice(
    sxml_item_heap *item_heap, const sxml_string_slice_request *request,
    sxml_item *item);

/*
 * Makes an xs:string item from UTF-8 bytes the caller already validated
 * (e.g. a subrange of an existing sxml_string) without re-validating UTF-8.
 * Writes the item, owned, to *item.
 */
SXML_NODISCARD sxml_status sxml_atomic_item_make_validated_string(
    sxml_item_heap *item_heap, sxml_string string, sxml_item *item);

/* A lookup of the UTF-8 byte offset of a 0-based codepoint index. */
typedef struct sxml_codepoint_offset_request {
    sxml_item source_item;
    sxml_string source_string;
    size_t codepoint_index;
} sxml_codepoint_offset_request;

/*
 * Returns the UTF-8 byte offset of request->codepoint_index (clamped to
 * source_string.utf8.byte_count). O(1) for ASCII and for large non-ASCII
 * string cells via a lazily built offset_checkpoint table (D339).
 */
size_t sxml_string_byte_offset_at(const sxml_codepoint_offset_request *request);

/*
 * Hashes raw UTF-8 bytes with the exact same hash sxml_atomic_item_hash
 * computes for any string-family atomic item (D339).
 */
uint64_t sxml_atomic_string_hash(sxml_byte_view utf8);

/*
 * True when item is a string-family atomic item (xs:string,
 * xs:untypedAtomic, xs:anyURI, or derived string type) whose UTF-8 bytes
 * equal utf8. Zero allocation (D339).
 */
bool sxml_atomic_item_equals_string_bytes(sxml_item item, sxml_byte_view utf8);

/*
 * sxml_atomic_item_compare with the name pool of item_heap, which orders
 * xs:QName and xs:NOTATION items by namespace URI, then local name, in
 * codepoint order (F&O 4.0, fn:compare). item_heap may be NULL: then QNames
 * with different expanded names give SXML_STATUS_UNSUPPORTED_FEATURE
 * (xdm.h has no name pool to compare them with; D60). Other failures as
 * for sxml_atomic_item_compare.
 */
SXML_NODISCARD sxml_status sxml_atomic_item_compare_in_heap(
    const sxml_item_heap *item_heap, const sxml_atomic_comparison *comparison,
    sxml_ordering *ordering);

/* ---------------------------------------------------------------- URIs */

/* A URI reference to resolve against a base URI (src/xdm_node.c). */
typedef struct sxml_uri_resolution_request {
    /* An absolute URI, or empty when there is no base. */
    sxml_byte_view base_uri;
    sxml_byte_view reference;
    /* Provides the memory of a resolved target URI. */
    sxml_allocator allocator;
} sxml_uri_resolution_request;

/* The target URI of a resolution. */
typedef struct sxml_uri_resolution {
    /* In memory, or request->reference itself when memory is NULL. */
    sxml_byte_view uri;
    /* Owned: release it through the request's allocator; NULL when nothing
       was allocated. */
    void *memory;
} sxml_uri_resolution;

/* True when text starts with a scheme followed by ":" (RFC 3986, section
   3.1, split as appendix B does): an absolute URI or a URI with a
   fragment. */
bool sxml_uri_has_scheme(sxml_byte_view text);
/* RFC 3986 sections 3.1 and 3.3: a colon before /, ? or # must
   terminate a valid scheme. */
bool sxml_uri_reference_scheme_is_valid(sxml_byte_view text);

/*
 * Resolves request->reference against request->base_uri (RFC 3986,
 * section 5.2.2, strict, with remove_dot_segments and the recomposition of
 * section 5.3) and writes the target URI to *resolution. A reference with a
 * scheme, and any reference when the base is empty, is the target as it is
 * (F&O 4.0, fn:resolve-uri: an absolute $href is returned unchanged).
 * Returns the allocator's failures and SXML_STATUS_ARITHMETIC_OVERFLOW;
 * *resolution is then untouched. Used by the processor's document loader
 * (fn:doc) and fn:resolve-uri.
 */
SXML_NODISCARD sxml_status sxml_uri_resolve(
    const sxml_uri_resolution_request *request,
    sxml_uri_resolution *resolution);
