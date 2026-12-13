/*
 * Maps and records (include/sxml/xdm.h; XDM 4.0, sections 8.2 and 8.3;
 * docs/DECISIONS.md D7, D37 and D61).
 *
 * Imitates src/memory.c for its lifecycle and failure paths and src/xdm.c
 * for its cells. A map item (SXML_ITEM_REPRESENTATION_MAP_CELL) points to
 * one of these cells, told apart by their cell class:
 *
 * - an entry block, made by sxml_map_make: the entries in entry order in
 *   one cell, plus a hash index for maps of more than
 *   SXML_MAP_SMALL_ENTRY_COUNT entries;
 * - a shared entry block with a bounded list of replacements and removals;
 * - a persistent map, made by sxml_map_put and sxml_map_remove: an entry
 *   tree and a key tree of map nodes, shared by path copying with the map
 *   it came from, so a change costs O(log n), not a copy of the map;
 * - a record, made by sxml_record_make: field values only; the field names
 *   and their index live once in the type registry, and field keys are
 *   made on first need.
 *
 * Keys compare by fn:atomic-equal and hash by sxml_atomic_item_hash, which
 * agree (F&O 4.0, section 2.2.1), so NaN finds NaN and xs:integer 1 finds
 * xs:double 1.0e0.
 */
#include "sxml/xdm.h"
#include "xdm_internal.h"
#include "xdm_map_internal.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/*
 * Entry blocks of at most this many entries have no hash index (a linear
 * search is as fast), and put and remove keep results of at most this many
 * entries as entry blocks, copied, rather than persistent maps.
 */
#define SXML_MAP_SMALL_ENTRY_COUNT 8

/* The first hash index size: twice the entries of the smallest indexed
   block, rounded up to a power of two. */
#define SXML_MAP_MINIMUM_HASH_SLOT_COUNT 32

/*
 * The stamp of the first entry of a persistent map made from an entry
 * block or record. Entries put last get stamps above it, entries put first
 * (sxml_map_put_first) stamps below it; every stamp costs a cell, so
 * neither side runs out.
 */
#define SXML_MAP_MIDDLE_ENTRY_STAMP (UINT64_C(1) << 63)

static const sxml_static_error sxml_map_duplicate_key_error = {
    .error_status = SXML_STATUS_DYNAMIC_ERROR,
    .code_local_name = SXML_BYTE_VIEW_INITIALIZER("XQDY0137"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "Two entries of a map constructor have the same key"),
};

/* ---------------------------------------------------------- Cell kinds */

/* One slot of a hash index; entry_number 0 marks a free slot. */
typedef struct sxml_hash_slot {
    uint64_t key_hash;
    /* The entry index plus one. */
    size_t entry_number;
} sxml_hash_slot;

/* An entry block: entries in entry order, each holding its references. */
typedef struct sxml_entry_block {
    sxml_cell cell;
    size_t entry_count;
    /* A power of two, or 0 without a hash index. */
    size_t hash_slot_count;
    sxml_hash_slot *hash_slots;
    sxml_map_entry entries[];
} sxml_entry_block;

typedef struct sxml_map_block_edit {
    size_t index;
    sxml_sequence value;
    bool is_removal;
} sxml_map_block_edit;

typedef struct sxml_map_block_edits {
    sxml_cell cell;
    sxml_entry_block *base;
    size_t count;
    size_t removed_count;
    /* Sorted by the index in base. */
    sxml_map_block_edit edits[];
} sxml_map_block_edits;

/*
 * A node of an entry tree or a key tree (AVL trees). Nodes are cells, so
 * trees share subtrees by reference. In a key tree the entry's value is the
 * empty sequence.
 */
typedef struct sxml_map_node {
    sxml_cell cell;
    struct sxml_map_node *left;
    struct sxml_map_node *right;
    uint64_t entry_stamp;
    uint64_t key_hash;
    /* Entries in the subtree rooted here, this one included. */
    size_t subtree_entry_count;
    /* 1 for a leaf. */
    size_t height;
    sxml_map_entry entry;
} sxml_map_node;

/* A persistent map: two trees over the same entries. The trees may
   extend a shared immutable entry block in insertion order. */
typedef struct sxml_persistent_map {
    sxml_cell cell;
    sxml_entry_block *prefix;
    /* Ordered by entry stamp; NULL when the map is empty. */
    sxml_map_node *entry_root;
    /* Ordered by key hash, then entry stamp. */
    sxml_map_node *key_root;
    /* The stamp of the next entry put last. */
    uint64_t next_entry_stamp;
    /* The stamp of the next entry put first. */
    uint64_t previous_entry_stamp;
} sxml_persistent_map;

/* A record: one value per field of its record type, in field order. */
typedef struct sxml_record_cell {
    sxml_cell cell;
    sxml_type_identifier record_type;
    size_t field_count;
    /* field_count xs:string items, side memory of the cell; NULL until
       first needed (a cache that does not change the value). */
    sxml_item *field_keys;
    sxml_sequence field_values[];
} sxml_record_cell;

static void sxml_entry_block_release_contents(sxml_cell *cell);
static void sxml_edited_block_release_contents(sxml_cell *cell);
static void sxml_map_node_release_contents(sxml_cell *cell);
static void sxml_persistent_map_release_contents(sxml_cell *cell);
static void sxml_record_cell_release_contents(sxml_cell *cell);

static const sxml_cell_class sxml_entry_block_class = {
    .class_name = SXML_BYTE_VIEW_INITIALIZER("map entry block"),
    .release_contents = sxml_entry_block_release_contents,
    .sequence_operations = NULL,
};

static const sxml_cell_class sxml_edited_block_class = {
    .class_name = SXML_BYTE_VIEW_INITIALIZER("edited map entry block"),
    .release_contents = sxml_edited_block_release_contents,
};

static const sxml_cell_class sxml_map_node_class = {
    .class_name = SXML_BYTE_VIEW_INITIALIZER("map node"),
    .release_contents = sxml_map_node_release_contents,
    .sequence_operations = NULL,
};

static const sxml_cell_class sxml_persistent_map_class = {
    .class_name = SXML_BYTE_VIEW_INITIALIZER("persistent map"),
    .release_contents = sxml_persistent_map_release_contents,
    .sequence_operations = NULL,
};

static const sxml_cell_class sxml_record_cell_class = {
    .class_name = SXML_BYTE_VIEW_INITIALIZER("record"),
    .release_contents = sxml_record_cell_release_contents,
    .sequence_operations = NULL,
};

/* Which cell a map item points to. */
typedef enum sxml_map_variety {
    SXML_MAP_VARIETY_NOT_A_MAP,
    SXML_MAP_VARIETY_ENTRY_BLOCK,
    SXML_MAP_VARIETY_EDITED_BLOCK,
    SXML_MAP_VARIETY_PERSISTENT_MAP,
    SXML_MAP_VARIETY_RECORD,
} sxml_map_variety;

static sxml_map_variety sxml_map_get_variety(sxml_item map) {
    if (sxml_item_get_representation(map) !=
        SXML_ITEM_REPRESENTATION_MAP_CELL) {
        return SXML_MAP_VARIETY_NOT_A_MAP;
    }
    const sxml_cell_class *cell_class = sxml_item_get_cell(map)->cell_class;
    if (cell_class == &sxml_entry_block_class) {
        return SXML_MAP_VARIETY_ENTRY_BLOCK;
    }
    if (cell_class == &sxml_persistent_map_class) {
        return SXML_MAP_VARIETY_PERSISTENT_MAP;
    }
    if (cell_class == &sxml_record_cell_class) {
        return SXML_MAP_VARIETY_RECORD;
    }
    if (cell_class == &sxml_edited_block_class) {
        return SXML_MAP_VARIETY_EDITED_BLOCK;
    }
    return SXML_MAP_VARIETY_NOT_A_MAP;
}

static sxml_entry_block *sxml_entry_block_of(sxml_item map) {
    return (sxml_entry_block *)sxml_item_get_cell(map);
}

static const sxml_map_block_edits *sxml_edited_block_of(sxml_item map) {
    return (const sxml_map_block_edits *)sxml_item_get_cell(map);
}

static sxml_persistent_map *sxml_persistent_map_of(sxml_item map) {
    return (sxml_persistent_map *)sxml_item_get_cell(map);
}

static sxml_record_cell *sxml_record_cell_of(sxml_item map) {
    return (sxml_record_cell *)sxml_item_get_cell(map);
}

/* A map item, owning the reference cell came with. */
static sxml_item sxml_map_item_from_cell(sxml_cell *cell,
                                         sxml_type_identifier annotation) {
    return sxml_item_from_cell(&(sxml_cell_item_request){
        .representation = SXML_ITEM_REPRESENTATION_MAP_CELL,
        .type_annotation = annotation,
        .primitive_type = sxml_builtin_type_identifier(SXML_TYPE_NONE),
        .cell = cell,
    });
}

static void sxml_map_entry_retain(sxml_map_entry entry) {
    sxml_item_retain(entry.key);
    sxml_sequence_retain(entry.value);
}

static void sxml_map_entry_release(sxml_map_entry entry) {
    sxml_item_release(entry.key);
    sxml_sequence_release(entry.value);
}

/* A key to look for, with its hash where the search needs one. */
typedef struct sxml_key_search {
    sxml_item key;
    uint64_t key_hash;
} sxml_key_search;

/* -------------------------------------------------------- Entry blocks */

static void sxml_entry_block_release_hash_slots(sxml_entry_block *block) {
    sxml_item_heap_release_bytes(
        block->cell.item_heap,
        (sxml_heap_bytes){.memory = block->hash_slots,
                          .byte_count =
                              block->hash_slot_count * sizeof(sxml_hash_slot)});
    block->hash_slots = NULL;
}

static void sxml_entry_block_release_contents(sxml_cell *cell) {
    sxml_entry_block *block = (sxml_entry_block *)cell;
    for (size_t entry_index = 0; entry_index < block->entry_count;
         entry_index += 1) {
        sxml_map_entry_release(block->entries[entry_index]);
    }
    sxml_entry_block_release_hash_slots(block);
}

static void sxml_edited_block_release_contents(sxml_cell *cell) {
    const sxml_map_block_edits *block = (const sxml_map_block_edits *)cell;
    for (size_t index = 0; index < block->count; ++index) {
        sxml_sequence_release(block->edits[index].value);
    }
    sxml_cell_release(&block->base->cell);
}

/* Frees a block that was never handed out. */
static void sxml_entry_block_discard(sxml_entry_block *block) {
    sxml_entry_block_release_contents(&block->cell);
    sxml_item_heap_discard_cell(&block->cell);
}

/*
 * Finds search->key among the block's entries. search->key_hash must be
 * the key's hash when the block has a hash index.
 */
static bool sxml_entry_block_find(const sxml_entry_block *block,
                                  const sxml_key_search *search,
                                  size_t *entry_index) {
    if (block->hash_slots == NULL) {
        for (size_t candidate_index = 0; candidate_index < block->entry_count;
             candidate_index += 1) {
            if (sxml_atomic_item_is_atomic_equal(
                    block->entries[candidate_index].key, search->key)) {
                *entry_index = candidate_index;
                return true;
            }
        }
        return false;
    }
    size_t slot_mask = block->hash_slot_count - 1;
    for (size_t slot_index = (size_t)search->key_hash & slot_mask;;
         slot_index = (slot_index + 1) & slot_mask) {
        const sxml_hash_slot *slot = &block->hash_slots[slot_index];
        if (slot->entry_number == 0) {
            return false;
        }
        if (slot->key_hash == search->key_hash &&
            sxml_atomic_item_is_atomic_equal(
                block->entries[slot->entry_number - 1].key, search->key)) {
            *entry_index = slot->entry_number - 1;
            return true;
        }
    }
}

/* Adds the entry at entry_index to the block's hash index. */
static void sxml_entry_block_index_entry(sxml_entry_block *block,
                                         const sxml_key_search *search,
                                         size_t entry_index) {
    size_t slot_mask = block->hash_slot_count - 1;
    size_t slot_index = (size_t)search->key_hash & slot_mask;
    while (block->hash_slots[slot_index].entry_number != 0) {
        slot_index = (slot_index + 1) & slot_mask;
    }
    block->hash_slots[slot_index] = (sxml_hash_slot){
        .key_hash = search->key_hash, .entry_number = entry_index + 1};
}

/* Gives block a hash index for entry_capacity entries, load at most 1/2. */
static sxml_status sxml_entry_block_allocate_hash_slots(sxml_entry_block *block,
                                                        size_t entry_capacity) {
    size_t hash_slot_count = SXML_MAP_MINIMUM_HASH_SLOT_COUNT;
    while (hash_slot_count / 2 < entry_capacity) {
        if (hash_slot_count > SIZE_MAX / 2) {
            return SXML_STATUS_LIMIT_EXCEEDED;
        }
        hash_slot_count *= 2;
    }
    size_t byte_count = 0;
    sxml_status status = sxml_size_multiply(
        hash_slot_count, sizeof(sxml_hash_slot), &byte_count);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_item_heap_allocate_bytes(
            block->cell.item_heap,
            (sxml_allocation_request){.byte_count = byte_count,
                                      .alignment = alignof(sxml_hash_slot)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    memset(memory, 0, byte_count);
    block->hash_slots = memory;
    block->hash_slot_count = hash_slot_count;
    return SXML_STATUS_OK;
}

/* Allocates an empty block with room for entry_capacity entries. */
static sxml_status sxml_entry_block_allocate(sxml_item_heap *item_heap,
                                             size_t entry_capacity,
                                             sxml_entry_block **block) {
    size_t entries_byte_count = 0;
    sxml_status status = sxml_size_multiply(
        entry_capacity, sizeof(sxml_map_entry), &entries_byte_count);
    size_t cell_byte_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_size_add(sizeof(sxml_entry_block), entries_byte_count,
                               &cell_byte_count);
    }
    sxml_cell *cell = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_item_heap_allocate_cell(
            item_heap,
            &(sxml_cell_request){.cell_class = &sxml_entry_block_class,
                                 .byte_count = cell_byte_count,
                                 .alignment = alignof(sxml_entry_block)},
            &cell);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_entry_block *new_block = (sxml_entry_block *)cell;
    new_block->entry_count = 0;
    new_block->hash_slot_count = 0;
    new_block->hash_slots = NULL;
    if (entry_capacity > SXML_MAP_SMALL_ENTRY_COUNT) {
        status =
            sxml_entry_block_allocate_hash_slots(new_block, entry_capacity);
        if (status != SXML_STATUS_OK) {
            sxml_item_heap_discard_cell(cell);
            return status;
        }
    }
    *block = new_block;
    return SXML_STATUS_OK;
}

sxml_status sxml_map_make_assembly(sxml_item_heap *heap, size_t capacity, sxml_item *map) {
    sxml_entry_block *block = NULL;
    const sxml_status status = sxml_entry_block_allocate(heap, capacity, &block);
    if (status == SXML_STATUS_OK) {
        *map = sxml_map_item_from_cell(&block->cell, sxml_builtin_type_identifier(SXML_TYPE_MAP));
    }
    return status;
}

static bool
sxml_duplicate_key_policy_is_valid(sxml_duplicate_key_policy policy) {
    switch (policy) {
    case SXML_DUPLICATE_KEY_POLICY_REJECT:
    case SXML_DUPLICATE_KEY_POLICY_USE_FIRST:
    case SXML_DUPLICATE_KEY_POLICY_USE_LAST:
        return true;
    }
    return false;
}

/*
 * Adds one entry to a block being made, applying the duplicate key policy.
 * Returns SXML_STATUS_DYNAMIC_ERROR for a rejected duplicate, without
 * filling an error record.
 */
static sxml_status sxml_entry_block_add(sxml_entry_block *block,
                                        const sxml_map_request *request,
                                        sxml_map_entry entry) {
    sxml_key_search search = {.key = entry.key, .key_hash = 0};
    if (block->hash_slots != NULL) {
        search.key_hash = sxml_atomic_item_hash(entry.key);
    }
    size_t entry_index = 0;
    if (sxml_entry_block_find(block, &search, &entry_index)) {
        switch (request->duplicate_key_policy) {
        case SXML_DUPLICATE_KEY_POLICY_REJECT:
            return SXML_STATUS_DYNAMIC_ERROR;
        case SXML_DUPLICATE_KEY_POLICY_USE_FIRST:
            return SXML_STATUS_OK;
        case SXML_DUPLICATE_KEY_POLICY_USE_LAST: {
            /* The first entry's key and position, the last one's value. */
            sxml_sequence_retain(entry.value);
            sxml_sequence_release(block->entries[entry_index].value);
            block->entries[entry_index].value = entry.value;
            return SXML_STATUS_OK;
        }
        }
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_map_entry_retain(entry);
    block->entries[block->entry_count] = entry;
    if (block->hash_slots != NULL) {
        sxml_entry_block_index_entry(block, &search, block->entry_count);
    }
    block->entry_count += 1;
    return SXML_STATUS_OK;
}

sxml_status sxml_map_make(sxml_item_heap *item_heap,
                          const sxml_map_request *request, sxml_item *map) {
    if (!sxml_duplicate_key_policy_is_valid(request->duplicate_key_policy)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_map_entry_view entries = request->map_entries;
    for (size_t entry_index = 0; entry_index < entries.map_entry_count;
         entry_index += 1) {
        if (!sxml_item_is_atomic(entries.map_entries[entry_index].key)) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
    }
    sxml_entry_block *block = NULL;
    sxml_status status =
        sxml_entry_block_allocate(item_heap, entries.map_entry_count, &block);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    for (size_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < entries.map_entry_count;
         entry_index += 1) {
        status = sxml_entry_block_add(block, request,
                                      entries.map_entries[entry_index]);
    }
    if (status != SXML_STATUS_OK) {
        sxml_entry_block_discard(block);
        if (status != SXML_STATUS_DYNAMIC_ERROR) {
            return status;
        }
        /* XPath 4.0, section 4.15.1.1: duplicate keys in a map
           constructor raise XQDY0137. */
        return sxml_error_record_report(request->error_record,
                                        &sxml_map_duplicate_key_error);
    }
    *map = sxml_map_item_from_cell(&block->cell,
                                   sxml_builtin_type_identifier(SXML_TYPE_MAP));
    return SXML_STATUS_OK;
}

sxml_status sxml_map_batch_merge_entries(sxml_item_heap *heap,
                                         const sxml_map_batch_merge *request,
                                         sxml_item *map) {
    sxml_entry_block *block = NULL;
    sxml_status status = sxml_entry_block_allocate(heap, request->entry_capacity, &block);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const sxml_map_request add = {.duplicate_key_policy = request->policy};
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(request->maps);
    while (status == SXML_STATUS_OK) {
        sxml_iteration_step next;
        status = sxml_sequence_iterator_next(&iterator, request->error_record, &next);
        if (status != SXML_STATUS_OK || !next.has_item) {
            break;
        }
        size_t count = 0;
        status = sxml_map_get_size(next.item, &count);
        if (status == SXML_STATUS_OK && count > request->entry_capacity - block->entry_count) {
            status = SXML_STATUS_INVALID_ARGUMENT;
        }
        sxml_map_entry_cursor cursor;
        if (status == SXML_STATUS_OK) {
            status = sxml_map_entry_cursor_start(next.item, &cursor);
        }
        for (size_t index = 0; index < count && status == SXML_STATUS_OK; index += 1) {
            sxml_map_entry_step step;
            status = sxml_map_entry_cursor_next(&cursor, &step);
            if (status == SXML_STATUS_OK) {
                status = step.has_entry ? sxml_entry_block_add(block, &add, step.entry)
                                        : SXML_STATUS_INVALID_ARGUMENT;
            }
        }
    }
    if (status != SXML_STATUS_OK) {
        sxml_entry_block_discard(block);
        return status;
    }
    *map = sxml_map_item_from_cell(&block->cell, sxml_builtin_type_identifier(SXML_TYPE_MAP));
    return SXML_STATUS_OK;
}

static sxml_status sxml_map_batch_append_keys(sxml_item_heap *heap,
                                               const sxml_map_key_append *request,
                                               sxml_item *map) {
    size_t base_count;
    sxml_status status = sxml_map_get_size(request->base, &base_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_entry_block *block = NULL;
    status = sxml_entry_block_allocate(heap, base_count + request->key_count, &block);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_entry_cursor cursor;
    status = sxml_map_entry_cursor_start(request->base, &cursor);
    if (status != SXML_STATUS_OK) {
        sxml_entry_block_discard(block);
        return status;
    }
    for (size_t index = 0; index < base_count; ++index) {
        sxml_map_entry_step step;
        status = sxml_map_entry_cursor_next(&cursor, &step);
        if (status != SXML_STATUS_OK || !step.has_entry) {
            sxml_entry_block_discard(block);
            return status == SXML_STATUS_OK ? SXML_STATUS_INVALID_ARGUMENT : status;
        }
        const sxml_map_entry entry = step.entry;
        sxml_map_entry_retain(entry);
        block->entries[block->entry_count] = entry;
        const sxml_key_search search = {.key = entry.key, .key_hash = sxml_atomic_item_hash(entry.key)};
        const size_t entry_index = block->entry_count;
        block->entry_count += 1;
        /* A batch has more than SXML_MAP_SMALL_ENTRY_COUNT entries, so
           the block has a hash index. */
        if (block->hash_slots != NULL) {
            sxml_entry_block_index_entry(block, &search, entry_index);
        }
    }
    const sxml_map_request add = {.duplicate_key_policy = SXML_DUPLICATE_KEY_POLICY_USE_FIRST};
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(request->keys);
    for (size_t index = 0; index < request->key_count; ++index) {
        sxml_iteration_step key;
        status = sxml_sequence_iterator_next(&iterator, NULL, &key);
        if (status != SXML_STATUS_OK || !key.has_item || !sxml_item_is_atomic(key.item)) {
            sxml_entry_block_discard(block);
            return status == SXML_STATUS_OK ? SXML_STATUS_INVALID_ARGUMENT : status;
        }
        status = sxml_entry_block_add(block, &add,
            (sxml_map_entry){.key = key.item, .value = request->value});
        if (status != SXML_STATUS_OK) {
            sxml_entry_block_discard(block);
            return status;
        }
    }
    *map = sxml_map_item_from_cell(&block->cell, sxml_builtin_type_identifier(SXML_TYPE_MAP));
    return SXML_STATUS_OK;
}

sxml_status sxml_map_append_keys(sxml_item_heap *heap, const sxml_map_key_append *request,
                                 sxml_item *map) {
    size_t base_count;
    sxml_status status = sxml_map_get_size(request->base, &base_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const size_t key_count = request->key_count;
    if (key_count >= 64 && key_count >= base_count / 4 &&
        base_count <= 65536 && key_count <= 65536 - base_count) {
        return sxml_map_batch_append_keys(heap, request, map);
    }
    sxml_item accumulator = request->base;
    sxml_item_retain(accumulator);
    sxml_sequence_iterator iterator = sxml_sequence_iterator_start(request->keys);
    for (size_t index = 0; index < key_count; ++index) {
        sxml_iteration_step key;
        status = sxml_sequence_iterator_next(&iterator, NULL, &key);
        if (status != SXML_STATUS_OK || !key.has_item || !sxml_item_is_atomic(key.item)) {
            status = status == SXML_STATUS_OK ? SXML_STATUS_INVALID_ARGUMENT : status;
            break;
        }
        status = sxml_map_assembly_put(heap, &accumulator,
            &(sxml_map_assembly_entry){.key = key.item, .value = request->value,
                                       .existing_entry = SXML_MAP_EXISTING_ENTRY_KEPT});
        if (status != SXML_STATUS_OK) {
            break;
        }
    }
    if (status != SXML_STATUS_OK) {
        sxml_item_release(accumulator);
        return status;
    }
    *map = accumulator;
    return SXML_STATUS_OK;
}

/* ------------------------------------------------------------ Map nodes */

static size_t sxml_map_node_get_height(const sxml_map_node *node) {
    return node == NULL ? 0 : node->height;
}

static size_t sxml_map_node_get_entry_count(const sxml_map_node *node) {
    return node == NULL ? 0 : node->subtree_entry_count;
}

static void sxml_map_node_retain(sxml_map_node *node) {
    if (node != NULL) {
        sxml_cell_retain(&node->cell);
    }
}

static void sxml_map_node_release(sxml_map_node *node) {
    if (node != NULL) {
        sxml_cell_release(&node->cell);
    }
}

static void sxml_map_node_release_contents(sxml_cell *cell) {
    sxml_map_node *node = (sxml_map_node *)cell;
    sxml_map_entry_release(node->entry);
    sxml_map_node_release(node->left);
    sxml_map_node_release(node->right);
}

/* What a node is made of; every pointer is borrowed and retained by the
   node made from it. */
typedef struct sxml_map_node_parts {
    sxml_map_entry entry;
    uint64_t entry_stamp;
    uint64_t key_hash;
    sxml_map_node *left;
    sxml_map_node *right;
} sxml_map_node_parts;

/* The parts of node, with its own subtrees. */
static sxml_map_node_parts sxml_map_node_get_parts(const sxml_map_node *node) {
    return (sxml_map_node_parts){.entry = node->entry,
                                 .entry_stamp = node->entry_stamp,
                                 .key_hash = node->key_hash,
                                 .left = node->left,
                                 .right = node->right};
}

/* The parts of node with other subtrees. */
static sxml_map_node_parts
sxml_map_node_get_parts_with(const sxml_map_node *node, sxml_map_node *left,
                             sxml_map_node *right) {
    sxml_map_node_parts parts = sxml_map_node_get_parts(node);
    parts.left = left;
    parts.right = right;
    return parts;
}

/* Makes a node from parts, without rebalancing, and writes it, owned. */
static sxml_status sxml_map_node_make(sxml_item_heap *item_heap,
                                      const sxml_map_node_parts *parts,
                                      sxml_map_node **node) {
    sxml_cell *cell = NULL;
    sxml_status status = sxml_item_heap_allocate_cell(
        item_heap,
        &(sxml_cell_request){.cell_class = &sxml_map_node_class,
                             .byte_count = sizeof(sxml_map_node),
                             .alignment = alignof(sxml_map_node)},
        &cell);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_node *new_node = (sxml_map_node *)cell;
    size_t left_height = sxml_map_node_get_height(parts->left);
    size_t right_height = sxml_map_node_get_height(parts->right);
    new_node->left = parts->left;
    new_node->right = parts->right;
    new_node->entry_stamp = parts->entry_stamp;
    new_node->key_hash = parts->key_hash;
    /* Entry counts are bounded by the memory the nodes take, so the sum
       cannot overflow. */
    new_node->subtree_entry_count = 1 +
                                    sxml_map_node_get_entry_count(parts->left) +
                                    sxml_map_node_get_entry_count(parts->right);
    new_node->height =
        1 + (left_height > right_height ? left_height : right_height);
    new_node->entry = parts->entry;
    sxml_map_entry_retain(parts->entry);
    sxml_map_node_retain(parts->left);
    sxml_map_node_retain(parts->right);
    *node = new_node;
    return SXML_STATUS_OK;
}

/* Makes the upper node of a rotation and the node above it. */
typedef struct sxml_rotation {
    /* The node that goes below, with its new subtrees. */
    sxml_map_node_parts lower;
    /* The node that goes on top; the lower node becomes its left subtree
       when lower_goes_left, else its right subtree. */
    const sxml_map_node *upper;
    sxml_map_node *upper_other_subtree;
    bool lower_goes_left;
} sxml_rotation;

static sxml_status sxml_map_node_rotate(sxml_item_heap *item_heap,
                                        const sxml_rotation *rotation,
                                        sxml_map_node **node) {
    sxml_map_node *lower = NULL;
    sxml_status status =
        sxml_map_node_make(item_heap, &rotation->lower, &lower);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_node_parts upper =
        rotation->lower_goes_left
            ? sxml_map_node_get_parts_with(rotation->upper, lower,
                                           rotation->upper_other_subtree)
            : sxml_map_node_get_parts_with(
                  rotation->upper, rotation->upper_other_subtree, lower);
    status = sxml_map_node_make(item_heap, &upper, node);
    sxml_map_node_release(lower);
    return status;
}

/*
 * Makes a node from parts whose subtrees are AVL trees with heights that
 * differ by at most 2, rotating so the result is an AVL tree, and writes
 * it, owned. One single or double rotation suffices after one insertion or
 * removal below.
 */
static sxml_status sxml_map_node_make_balanced(sxml_item_heap *item_heap,
                                               const sxml_map_node_parts *parts,
                                               sxml_map_node **node) {
    size_t left_height = sxml_map_node_get_height(parts->left);
    size_t right_height = sxml_map_node_get_height(parts->right);
    if (left_height > right_height + 1) {
        const sxml_map_node *left = parts->left;
        if (sxml_map_node_get_height(left->left) >=
            sxml_map_node_get_height(left->right)) {
            /* Single right rotation. */
            sxml_map_node_parts lower = *parts;
            lower.left = left->right;
            return sxml_map_node_rotate(
                item_heap,
                &(sxml_rotation){.lower = lower,
                                 .upper = left,
                                 .upper_other_subtree = left->left,
                                 .lower_goes_left = false},
                node);
        }
        /* Double rotation: left's right child goes on top. */
        const sxml_map_node *middle = left->right;
        sxml_map_node *new_left = NULL;
        sxml_map_node_parts left_parts =
            sxml_map_node_get_parts_with(left, left->left, middle->left);
        sxml_status status =
            sxml_map_node_make(item_heap, &left_parts, &new_left);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_map_node_parts lower = *parts;
        lower.left = middle->right;
        status = sxml_map_node_rotate(
            item_heap,
            &(sxml_rotation){.lower = lower,
                             .upper = middle,
                             .upper_other_subtree = new_left,
                             .lower_goes_left = false},
            node);
        sxml_map_node_release(new_left);
        return status;
    }
    if (right_height > left_height + 1) {
        const sxml_map_node *right = parts->right;
        if (sxml_map_node_get_height(right->right) >=
            sxml_map_node_get_height(right->left)) {
            /* Single left rotation. */
            sxml_map_node_parts lower = *parts;
            lower.right = right->left;
            return sxml_map_node_rotate(
                item_heap,
                &(sxml_rotation){.lower = lower,
                                 .upper = right,
                                 .upper_other_subtree = right->right,
                                 .lower_goes_left = true},
                node);
        }
        /* Double rotation: right's left child goes on top. */
        const sxml_map_node *middle = right->left;
        sxml_map_node *new_right = NULL;
        sxml_map_node_parts right_parts =
            sxml_map_node_get_parts_with(right, middle->right, right->right);
        sxml_status status =
            sxml_map_node_make(item_heap, &right_parts, &new_right);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_map_node_parts lower = *parts;
        lower.right = middle->left;
        status = sxml_map_node_rotate(
            item_heap,
            &(sxml_rotation){.lower = lower,
                             .upper = middle,
                             .upper_other_subtree = new_right,
                             .lower_goes_left = true},
            node);
        sxml_map_node_release(new_right);
        return status;
    }
    return sxml_map_node_make(item_heap, parts, node);
}

/* ---------------------------------------------------------------- Trees */

/* The two orders of map nodes. */
typedef enum sxml_map_tree_kind {
    /* By entry stamp: entry order. */
    SXML_MAP_TREE_KIND_ENTRY,
    /* By key hash, then entry stamp. */
    SXML_MAP_TREE_KIND_KEY,
} sxml_map_tree_kind;

static sxml_ordering sxml_compare_unsigned(uint64_t first, uint64_t second) {
    if (first < second) {
        return SXML_ORDERING_LESS;
    }
    return first > second ? SXML_ORDERING_GREATER : SXML_ORDERING_EQUAL;
}

/* Where a node with these stamp and hash goes relative to node. */
typedef struct sxml_map_tree_position {
    sxml_map_tree_kind tree_kind;
    uint64_t entry_stamp;
    uint64_t key_hash;
} sxml_map_tree_position;

static sxml_ordering
sxml_map_tree_position_compare(const sxml_map_tree_position *position,
                               const sxml_map_node *node) {
    switch (position->tree_kind) {
    case SXML_MAP_TREE_KIND_ENTRY:
        return sxml_compare_unsigned(position->entry_stamp, node->entry_stamp);
    case SXML_MAP_TREE_KIND_KEY: {
        sxml_ordering ordering =
            sxml_compare_unsigned(position->key_hash, node->key_hash);
        return ordering != SXML_ORDERING_EQUAL
                   ? ordering
                   : sxml_compare_unsigned(position->entry_stamp,
                                           node->entry_stamp);
    }
    }
    return SXML_ORDERING_EQUAL;
}

/*
 * The most nodes a walk over a map tree keeps: the nodes on a path from the
 * root, or the pending subtrees of a search or a build. An AVL tree of
 * height h has at least F(h + 2) - 1 nodes (F the Fibonacci numbers), and
 * F(94) - 1 is more than 2^64 - 1, so a tree of nodes that fit in any
 * address space is at most 91 high; a perfectly balanced build of n parts
 * keeps at most log2(n) + 2 <= 66 frames. Walks therefore keep their nodes
 * in fixed arrays on the C stack, need no allocation and do not recurse
 * (D71).
 */
#define SXML_MAP_TREE_PATH_CAPACITY SXML_MAP_CURSOR_PATH_CAPACITY

/*
 * The nodes from a root down to a position, each with the side the path
 * leaves it by. A path is made again from the bottom up after a change
 * below it (path copying, D61); when replacement is not NULL, the node at
 * replaced_depth is made with replacement's entry, stamp and hash instead
 * of its own.
 */
typedef struct sxml_map_tree_path {
    const sxml_map_node *nodes[SXML_MAP_TREE_PATH_CAPACITY];
    bool goes_left[SXML_MAP_TREE_PATH_CAPACITY];
    size_t node_count;
    /* A private accumulator can reuse this many unshared ancestors. */
    size_t exclusive_prefix;
    size_t replaced_depth;
    const sxml_map_node *replacement;
} sxml_map_tree_path;

/* One step of a path: a node and the side the path leaves it by. */
typedef struct sxml_map_tree_step {
    const sxml_map_node *node;
    bool goes_left;
} sxml_map_tree_step;

/* Appends step to path and writes its child on that side to *child.
   Returns false, appending nothing, when the path is full (not reached:
   see SXML_MAP_TREE_PATH_CAPACITY). */
static bool sxml_map_tree_path_append(sxml_map_tree_path *path,
                                      sxml_map_tree_step step,
                                      const sxml_map_node **child) {
    if (path->node_count == SXML_MAP_TREE_PATH_CAPACITY) {
        return false;
    }
    path->nodes[path->node_count] = step.node;
    path->goes_left[path->node_count] = step.goes_left;
    path->node_count += 1;
    *child = step.goes_left ? step.node->left : step.node->right;
    return true;
}

/*
 * Makes the nodes of path again from the bottom up, the last one with
 * *subtree (owned) as the child the path leaves it by, each one above with
 * the node made below it, rebalancing on the way (a node whose subtree
 * heights did not change is made as it was). Takes *subtree over and
 * replaces it with the new root, owned. On failure releases what it made
 * and writes nothing.
 */
static sxml_status sxml_map_tree_path_rebuild(sxml_item_heap *item_heap,
                                              const sxml_map_tree_path *path,
                                              sxml_map_node **subtree) {
    sxml_map_node *current = *subtree;
    for (size_t depth = path->node_count; depth > 0; depth -= 1) {
        const sxml_map_node *node = path->nodes[depth - 1];
        const sxml_map_node *source =
            path->replacement != NULL && depth - 1 == path->replaced_depth
                ? path->replacement
                : node;
        sxml_map_node_parts parts =
            path->goes_left[depth - 1]
                ? sxml_map_node_get_parts_with(source, current, node->right)
                : sxml_map_node_get_parts_with(source, node->left, current);
        if (depth <= path->exclusive_prefix) {
            const size_t left_height = sxml_map_node_get_height(parts.left);
            const size_t right_height = sxml_map_node_get_height(parts.right);
            if (left_height <= right_height + 1 && right_height <= left_height + 1) {
                /* The edge takes over current's local reference. Keep an
                   owned reference to this node for the next iteration. */
                sxml_map_node *editable = (sxml_map_node *)node;
                sxml_map_node **edge = path->goes_left[depth - 1] ? &editable->left : &editable->right;
                sxml_map_node_release(*edge);
                *edge = current;
                editable->height = 1 + (left_height > right_height ? left_height : right_height);
                editable->subtree_entry_count = 1 + sxml_map_node_get_entry_count(parts.left) +
                                                    sxml_map_node_get_entry_count(parts.right);
                sxml_map_node_retain(editable);
                current = editable;
                continue;
            }
        }
        sxml_map_node *new_node = NULL;
        sxml_status status =
            sxml_map_node_make_balanced(item_heap, &parts, &new_node);
        sxml_map_node_release(current);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        current = new_node;
    }
    *subtree = current;
    return SXML_STATUS_OK;
}

/* A node to insert into a tree that does not hold its position. */
typedef struct sxml_map_tree_insertion {
    sxml_map_tree_kind tree_kind;
    /* Borrowed; NULL for an empty tree. */
    sxml_map_node *root;
    /* Its subtrees are ignored. */
    sxml_map_node_parts parts;
    bool edits_unshared_nodes;
} sxml_map_tree_insertion;

/* Writes the tree with the node inserted, owned, to *new_root. */
static sxml_status
sxml_map_tree_insert(sxml_item_heap *item_heap,
                     const sxml_map_tree_insertion *insertion,
                     sxml_map_node **new_root) {
    sxml_map_tree_position position = {.tree_kind = insertion->tree_kind,
                                       .entry_stamp =
                                           insertion->parts.entry_stamp,
                                       .key_hash = insertion->parts.key_hash};
    sxml_map_tree_path path = {
        .node_count = 0, .replaced_depth = 0, .replacement = NULL};
    const sxml_map_node *node = insertion->root;
    bool can_edit = insertion->edits_unshared_nodes;
    while (node != NULL) {
        can_edit = can_edit && node->cell.state.reference_count == 1;
        if (can_edit) {
            path.exclusive_prefix += 1;
        }
        bool goes_left = sxml_map_tree_position_compare(&position, node) ==
                         SXML_ORDERING_LESS;
        if (!sxml_map_tree_path_append(
                &path,
                (sxml_map_tree_step){.node = node, .goes_left = goes_left},
                &node)) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
    }
    sxml_map_node_parts leaf = insertion->parts;
    leaf.left = NULL;
    leaf.right = NULL;
    sxml_map_node *subtree = NULL;
    sxml_status status = sxml_map_node_make(item_heap, &leaf, &subtree);
    if (status == SXML_STATUS_OK) {
        status = sxml_map_tree_path_rebuild(item_heap, &path, &subtree);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *new_root = subtree;
    return SXML_STATUS_OK;
}

/* A node to remove from a tree that holds its position. */
typedef struct sxml_map_tree_removal {
    sxml_map_node *root;
    sxml_map_tree_position position;
} sxml_map_tree_removal;

/* Writes the tree without the node, owned (NULL when empty), to
 *new_root. */
static sxml_status sxml_map_tree_remove(sxml_item_heap *item_heap,
                                        const sxml_map_tree_removal *removal,
                                        sxml_map_node **new_root) {
    sxml_map_tree_path path = {
        .node_count = 0, .replaced_depth = 0, .replacement = NULL};
    const sxml_map_node *node = removal->root;
    for (;;) {
        if (node == NULL) {
            /* Not reached: the caller found the position in this tree. */
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        sxml_ordering ordering =
            sxml_map_tree_position_compare(&removal->position, node);
        if (ordering == SXML_ORDERING_EQUAL) {
            break;
        }
        if (!sxml_map_tree_path_append(
                &path,
                (sxml_map_tree_step){.node = node,
                                     .goes_left =
                                         ordering == SXML_ORDERING_LESS},
                &node)) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
    }
    sxml_map_node *subtree = NULL;
    if (node->left == NULL || node->right == NULL) {
        subtree = node->left == NULL ? node->right : node->left;
    } else {
        /* The successor, the leftmost node of the right subtree, takes the
           removed node's place and leaves the right subtree; its own right
           subtree takes its place there. */
        path.replaced_depth = path.node_count;
        const sxml_map_node *successor = NULL;
        bool is_appended = sxml_map_tree_path_append(
            &path, (sxml_map_tree_step){.node = node, .goes_left = false},
            &successor);
        while (is_appended && successor->left != NULL) {
            is_appended = sxml_map_tree_path_append(
                &path,
                (sxml_map_tree_step){.node = successor, .goes_left = true},
                &successor);
        }
        if (!is_appended) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        path.replacement = successor;
        subtree = successor->right;
    }
    sxml_map_node_retain(subtree);
    sxml_status status = sxml_map_tree_path_rebuild(item_heap, &path, &subtree);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *new_root = subtree;
    return SXML_STATUS_OK;
}

/* A new value for the entry with entry_stamp, which root holds. */
typedef struct sxml_entry_tree_replacement {
    sxml_map_node *root;
    uint64_t entry_stamp;
    sxml_sequence value;
} sxml_entry_tree_replacement;

/* Writes the entry tree with the value replaced, owned, to *new_root. The
   shape does not change, so no rotation happens. */
static sxml_status
sxml_entry_tree_replace_value(sxml_item_heap *item_heap,
                              const sxml_entry_tree_replacement *replacement,
                              sxml_map_node **new_root) {
    sxml_map_tree_path path = {
        .node_count = 0, .replaced_depth = 0, .replacement = NULL};
    const sxml_map_node *node = replacement->root;
    for (;;) {
        if (node == NULL) {
            /* Not reached: the caller found the stamp in this tree. */
            return SXML_STATUS_INVALID_ARGUMENT;
        }
        sxml_ordering ordering =
            sxml_compare_unsigned(replacement->entry_stamp, node->entry_stamp);
        if (ordering == SXML_ORDERING_EQUAL) {
            break;
        }
        if (!sxml_map_tree_path_append(
                &path,
                (sxml_map_tree_step){.node = node,
                                     .goes_left =
                                         ordering == SXML_ORDERING_LESS},
                &node)) {
            return SXML_STATUS_INVALID_ARGUMENT;
        }
    }
    sxml_map_node_parts parts = sxml_map_node_get_parts(node);
    parts.entry.value = replacement->value;
    sxml_map_node *subtree = NULL;
    sxml_status status = sxml_map_node_make(item_heap, &parts, &subtree);
    if (status == SXML_STATUS_OK) {
        status = sxml_map_tree_path_rebuild(item_heap, &path, &subtree);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *new_root = subtree;
    return SXML_STATUS_OK;
}

/* The node at entry_index of an entry tree, or NULL past the end. */
static const sxml_map_node *sxml_entry_tree_get_node(const sxml_map_node *root,
                                                     size_t entry_index) {
    const sxml_map_node *node = root;
    size_t remaining_index = entry_index;
    while (node != NULL) {
        size_t left_count = sxml_map_node_get_entry_count(node->left);
        if (remaining_index < left_count) {
            node = node->left;
        } else if (remaining_index == left_count) {
            return node;
        } else {
            remaining_index -= left_count + 1;
            node = node->right;
        }
    }
    return NULL;
}

/* A node of an entry tree, found by stamp, and its entry index. */
typedef struct sxml_entry_tree_position {
    const sxml_map_node *node;
    size_t entry_index;
} sxml_entry_tree_position;

/* Finds the node with entry_stamp, which root holds. */
static sxml_entry_tree_position
sxml_entry_tree_find_stamp(const sxml_map_node *root, uint64_t entry_stamp) {
    const sxml_map_node *node = root;
    size_t entries_before = 0;
    while (node != NULL) {
        sxml_ordering ordering =
            sxml_compare_unsigned(entry_stamp, node->entry_stamp);
        if (ordering == SXML_ORDERING_EQUAL) {
            break;
        }
        if (ordering == SXML_ORDERING_LESS) {
            node = node->left;
        } else {
            entries_before += sxml_map_node_get_entry_count(node->left) + 1;
            node = node->right;
        }
    }
    return (sxml_entry_tree_position){
        .node = node,
        .entry_index =
            entries_before +
            (node == NULL ? 0 : sxml_map_node_get_entry_count(node->left))};
}


/*
 * Finds the key in a key tree. Keys with equal hashes sit in one range of
 * the order, possibly in both subtrees of a node with that hash, so the
 * search visits every node of the hash (few: the hash is 64 bits), left
 * subtree first. Each pending right subtree is the right child of a
 * different node on the path to the current one, so the pending ones fit
 * in SXML_MAP_TREE_PATH_CAPACITY.
 */
static const sxml_map_node *sxml_key_tree_find(const sxml_map_node *root,
                                               const sxml_key_search *search) {
    const sxml_map_node *pending_subtrees[SXML_MAP_TREE_PATH_CAPACITY];
    size_t pending_subtree_count = 0;
    const sxml_map_node *node = root;
    for (;;) {
        if (node == NULL) {
            if (pending_subtree_count == 0) {
                return NULL;
            }
            pending_subtree_count -= 1;
            node = pending_subtrees[pending_subtree_count];
        } else if (search->key_hash < node->key_hash) {
            node = node->left;
        } else if (search->key_hash > node->key_hash) {
            node = node->right;
        } else if (sxml_atomic_item_is_atomic_equal(node->entry.key,
                                                    search->key)) {
            return node;
        } else if (pending_subtree_count == SXML_MAP_TREE_PATH_CAPACITY) {
            /* Not reached: see SXML_MAP_TREE_PATH_CAPACITY. */
            return NULL;
        } else {
            pending_subtrees[pending_subtree_count] = node->right;
            pending_subtree_count += 1;
            node = node->left;
        }
    }
}

typedef struct sxml_map_node_parts_view {
    const sxml_map_node_parts *parts;
    size_t part_count;
} sxml_map_node_parts_view;

/* What a frame of a tree build does next. */
typedef enum sxml_map_tree_build_stage {
    SXML_MAP_TREE_BUILD_STAGE_BUILD_LEFT,
    SXML_MAP_TREE_BUILD_STAGE_BUILD_RIGHT,
    SXML_MAP_TREE_BUILD_STAGE_MAKE_NODE,
} sxml_map_tree_build_stage;

/* A subtree being built from part_count parts from first_part_index: the
   middle part is its root, the parts before and after its subtrees. */
typedef struct sxml_map_tree_build_frame {
    size_t first_part_index;
    size_t part_count;
    /* Owned once built; NULL before. */
    sxml_map_node *left;
    sxml_map_tree_build_stage stage;
} sxml_map_tree_build_frame;

/* The frames of a tree build, outermost first. */
typedef struct sxml_map_tree_build_stack {
    sxml_map_tree_build_frame frames[SXML_MAP_TREE_PATH_CAPACITY];
    size_t frame_count;
} sxml_map_tree_build_stack;

/* Starts building a subtree of part_count parts from first_part_index.
   Returns false when the stack is full (not reached: halving the parts at
   every level keeps at most log2(n) + 2 frames). */
static bool sxml_map_tree_build_stack_push(sxml_map_tree_build_stack *stack,
                                           size_t first_part_index,
                                           size_t part_count) {
    if (stack->frame_count == SXML_MAP_TREE_PATH_CAPACITY) {
        return false;
    }
    stack->frames[stack->frame_count] = (sxml_map_tree_build_frame){
        .first_part_index = first_part_index,
        .part_count = part_count,
        .left = NULL,
        .stage = SXML_MAP_TREE_BUILD_STAGE_BUILD_LEFT};
    stack->frame_count += 1;
    return true;
}

/*
 * Builds a perfectly balanced tree from parts in tree order and writes it,
 * owned (NULL for no parts), to *root: the middle part (at part_count / 2)
 * is the root, the parts before it the left subtree and the parts after it
 * the right subtree, built the same way, in a loop over an explicit stack.
 */
static sxml_status sxml_map_tree_build(sxml_item_heap *item_heap,
                                       sxml_map_node_parts_view parts,
                                       sxml_map_node **root) {
    sxml_map_tree_build_stack stack = {.frame_count = 0};
    /* The subtree the innermost finished frame built, owned. */
    sxml_map_node *built = NULL;
    sxml_status status = SXML_STATUS_OK;
    if (!sxml_map_tree_build_stack_push(&stack, 0, parts.part_count)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    while (stack.frame_count > 0 && status == SXML_STATUS_OK) {
        sxml_map_tree_build_frame *frame = &stack.frames[stack.frame_count - 1];
        size_t middle = frame->part_count / 2;
        if (frame->part_count == 0) {
            built = NULL;
            stack.frame_count -= 1;
            continue;
        }
        switch (frame->stage) {
        case SXML_MAP_TREE_BUILD_STAGE_BUILD_LEFT:
            frame->stage = SXML_MAP_TREE_BUILD_STAGE_BUILD_RIGHT;
            if (!sxml_map_tree_build_stack_push(
                    &stack, frame->first_part_index, middle)) {
                status = SXML_STATUS_INVALID_ARGUMENT;
            }
            break;
        case SXML_MAP_TREE_BUILD_STAGE_BUILD_RIGHT:
            frame->left = built;
            built = NULL;
            frame->stage = SXML_MAP_TREE_BUILD_STAGE_MAKE_NODE;
            if (!sxml_map_tree_build_stack_push(
                    &stack, frame->first_part_index + middle + 1,
                    frame->part_count - middle - 1)) {
                status = SXML_STATUS_INVALID_ARGUMENT;
            }
            break;
        case SXML_MAP_TREE_BUILD_STAGE_MAKE_NODE: {
            sxml_map_node *right = built;
            built = NULL;
            sxml_map_node_parts middle_parts =
                parts.parts[frame->first_part_index + middle];
            middle_parts.left = frame->left;
            middle_parts.right = right;
            status = sxml_map_node_make(item_heap, &middle_parts, &built);
            sxml_map_node_release(frame->left);
            frame->left = NULL;
            sxml_map_node_release(right);
            stack.frame_count -= 1;
            break;
        }
        }
    }
    if (status != SXML_STATUS_OK) {
        for (size_t frame_index = 0; frame_index < stack.frame_count;
             frame_index += 1) {
            sxml_map_node_release(stack.frames[frame_index].left);
        }
        return status;
    }
    *root = built;
    return SXML_STATUS_OK;
}

/* ------------------------------------------------------ Persistent maps */

static void sxml_persistent_map_release_contents(sxml_cell *cell) {
    sxml_persistent_map *map = (sxml_persistent_map *)cell;
    if (map->prefix != NULL) {
        sxml_cell_release(&map->prefix->cell);
    }
    sxml_map_node_release(map->entry_root);
    sxml_map_node_release(map->key_root);
}

/* The trees of a persistent map to make. */
typedef struct sxml_persistent_map_parts {
    /* Borrowed. */
    sxml_entry_block *prefix;
    sxml_map_node *entry_root;
    sxml_map_node *key_root;
    uint64_t next_entry_stamp;
    uint64_t previous_entry_stamp;
} sxml_persistent_map_parts;

/* Makes a persistent map and writes it, owned, to *map. Takes the roots,
   on failure too. */
static sxml_status
sxml_persistent_map_make_taking(sxml_item_heap *item_heap,
                                const sxml_persistent_map_parts *parts,
                                sxml_item *map) {
    sxml_cell *cell = NULL;
    sxml_status status = sxml_item_heap_allocate_cell(
        item_heap,
        &(sxml_cell_request){.cell_class = &sxml_persistent_map_class,
                             .byte_count = sizeof(sxml_persistent_map),
                             .alignment = alignof(sxml_persistent_map)},
        &cell);
    if (status != SXML_STATUS_OK) {
        sxml_map_node_release(parts->entry_root);
        sxml_map_node_release(parts->key_root);
        return status;
    }
    sxml_persistent_map *persistent_map = (sxml_persistent_map *)cell;
    persistent_map->prefix = parts->prefix;
    if (parts->prefix != NULL) {
        sxml_cell_retain(&parts->prefix->cell);
    }
    persistent_map->entry_root = parts->entry_root;
    persistent_map->key_root = parts->key_root;
    persistent_map->next_entry_stamp = parts->next_entry_stamp;
    persistent_map->previous_entry_stamp = parts->previous_entry_stamp;
    *map = sxml_map_item_from_cell(cell,
                                   sxml_builtin_type_identifier(SXML_TYPE_MAP));
    return SXML_STATUS_OK;
}

/*
 * Key tree order for qsort (whose comparison signature this is): key hash,
 * then entry stamp.
 */
static int sxml_map_node_parts_compare_in_key_order(const void *first,
                                                    const void *second) {
    const sxml_map_node_parts *first_parts = first;
    const sxml_map_node_parts *second_parts = second;
    sxml_ordering ordering =
        sxml_compare_unsigned(first_parts->key_hash, second_parts->key_hash);
    if (ordering == SXML_ORDERING_EQUAL) {
        ordering = sxml_compare_unsigned(first_parts->entry_stamp,
                                         second_parts->entry_stamp);
    }
    return (int)ordering;
}

/* Parts that may be reordered. */
typedef struct sxml_map_node_parts_list {
    sxml_map_node_parts *parts;
    size_t part_count;
} sxml_map_node_parts_list;

/* Builds both trees from parts in entry order (and reorders them). */
static sxml_status sxml_persistent_map_build(sxml_item_heap *item_heap,
                                             sxml_map_node_parts_list list,
                                             sxml_persistent_map_parts *trees) {
    sxml_map_node_parts *parts = list.parts;
    sxml_map_node_parts_view view = {.parts = parts,
                                     .part_count = list.part_count};
    sxml_status status =
        sxml_map_tree_build(item_heap, view, &trees->entry_root);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    for (size_t part_index = 0; part_index < view.part_count; part_index += 1) {
        /* Key tree nodes hold no values. */
        parts[part_index].entry.value = (sxml_sequence){0};
    }
    qsort(parts, view.part_count, sizeof(sxml_map_node_parts),
          sxml_map_node_parts_compare_in_key_order);
    status = sxml_map_tree_build(item_heap, view, &trees->key_root);
    if (status != SXML_STATUS_OK) {
        sxml_map_node_release(trees->entry_root);
        trees->entry_root = NULL;
    }
    return status;
}

/*
 * Materializes the map's entries in two persistent trees and writes it,
 * owned, to *persistent_map. O(n log n).
 */
static sxml_status sxml_persistent_map_make_from(sxml_item_heap *item_heap,
                                                 sxml_item map,
                                                 sxml_item *persistent_map) {
    size_t entry_count = 0;
    sxml_status status = sxml_map_get_size(map, &entry_count);
    size_t byte_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_size_multiply(entry_count, sizeof(sxml_map_node_parts),
                                    &byte_count);
    }
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_item_heap_allocate_bytes(
            item_heap,
            (sxml_allocation_request){.byte_count = byte_count,
                                      .alignment =
                                          alignof(sxml_map_node_parts)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_node_parts *parts = memory;
    sxml_map_entry_cursor cursor;
    status = sxml_map_entry_cursor_start(map, &cursor);
    for (size_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < entry_count;
         entry_index += 1) {
        sxml_map_entry_step step;
        status = sxml_map_entry_cursor_next(&cursor, &step);
        if (status == SXML_STATUS_OK && !step.has_entry) {
            status = SXML_STATUS_INVALID_ARGUMENT;
        }
        if (status == SXML_STATUS_OK) {
            const sxml_map_entry entry = step.entry;
            parts[entry_index] = (sxml_map_node_parts){
                .entry = entry,
                .entry_stamp = SXML_MAP_MIDDLE_ENTRY_STAMP + entry_index,
                .key_hash = sxml_atomic_item_hash(entry.key),
                .left = NULL,
                .right = NULL};
        }
    }
    sxml_persistent_map_parts trees = {
        .entry_root = NULL,
        .key_root = NULL,
        .next_entry_stamp = SXML_MAP_MIDDLE_ENTRY_STAMP + entry_count,
        .previous_entry_stamp = SXML_MAP_MIDDLE_ENTRY_STAMP - 1};
    if (status == SXML_STATUS_OK) {
        status = sxml_persistent_map_build(
            item_heap,
            (sxml_map_node_parts_list){.parts = parts,
                                       .part_count = entry_count},
            &trees);
    }
    sxml_item_heap_release_bytes(
        item_heap,
        (sxml_heap_bytes){.memory = memory, .byte_count = byte_count});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_persistent_map_make_taking(item_heap, &trees, persistent_map);
}

/* A new key to add to a persistent map, first or last. */
typedef struct sxml_persistent_map_insertion {
    /* update->map is a persistent map without update->key. */
    const sxml_map_update *update;
    uint64_t key_hash;
    bool is_first;
} sxml_persistent_map_insertion;

static sxml_status
sxml_persistent_map_insert(sxml_item_heap *item_heap,
                           const sxml_persistent_map_insertion *insertion,
                           sxml_item *map) {
    const sxml_map_update *update = insertion->update;
    const sxml_persistent_map *old_map = sxml_persistent_map_of(update->map);
    sxml_persistent_map_parts trees = {
        .prefix = old_map->prefix,
        .entry_root = NULL,
        .key_root = NULL,
        .next_entry_stamp = old_map->next_entry_stamp,
        .previous_entry_stamp = old_map->previous_entry_stamp};
    sxml_map_node_parts parts = {
        .entry = {.key = update->key, .value = update->value},
        .entry_stamp = insertion->is_first ? old_map->previous_entry_stamp
                                           : old_map->next_entry_stamp,
        .key_hash = insertion->key_hash,
        .left = NULL,
        .right = NULL};
    sxml_status status = sxml_map_tree_insert(
        item_heap,
        &(sxml_map_tree_insertion){.tree_kind = SXML_MAP_TREE_KIND_ENTRY,
                                   .root = old_map->entry_root,
                                   .parts = parts},
        &trees.entry_root);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    parts.entry.value = (sxml_sequence){0};
    status = sxml_map_tree_insert(
        item_heap,
        &(sxml_map_tree_insertion){.tree_kind = SXML_MAP_TREE_KIND_KEY,
                                   .root = old_map->key_root,
                                   .parts = parts},
        &trees.key_root);
    if (status != SXML_STATUS_OK) {
        sxml_map_node_release(trees.entry_root);
        return status;
    }
    if (insertion->is_first) {
        trees.previous_entry_stamp -= 1;
    } else {
        trees.next_entry_stamp += 1;
    }
    return sxml_persistent_map_make_taking(item_heap, &trees, map);
}

/* How a map change treats the requested key. */
typedef enum sxml_map_change_kind {
    SXML_MAP_CHANGE_KIND_PUT,
    SXML_MAP_CHANGE_KIND_PUT_IF_ABSENT,
    SXML_MAP_CHANGE_KIND_REMOVE,
} sxml_map_change_kind;

/*
 * Applies a change to an entry block or record: as a copy when the result
 * is small, through a shared block edit when eligible, or on a persistent tree.
 */
typedef struct sxml_map_change {
    const sxml_map_update *update;
    sxml_map_change_kind change_kind;
} sxml_map_change;

/* change is a put or a put-if-absent. */
static sxml_status sxml_persistent_map_put(sxml_item_heap *item_heap,
                                           const sxml_map_change *change,
                                           sxml_item *map) {
    const sxml_map_update *update = change->update;
    const bool keeps_existing = change->change_kind == SXML_MAP_CHANGE_KIND_PUT_IF_ABSENT;
    const sxml_persistent_map *old_map = sxml_persistent_map_of(update->map);
    sxml_key_search search = {.key = update->key,
                              .key_hash = sxml_atomic_item_hash(update->key)};
    const sxml_map_node *key_node =
        sxml_key_tree_find(old_map->key_root, &search);
    if (key_node != NULL && keeps_existing) {
        sxml_item_retain(update->map);
        *map = update->map;
        return SXML_STATUS_OK;
    }
    sxml_persistent_map_parts trees = {
        .prefix = old_map->prefix,
        .entry_root = NULL,
        .key_root = NULL,
        .next_entry_stamp = old_map->next_entry_stamp,
        .previous_entry_stamp = old_map->previous_entry_stamp};
    if (key_node != NULL) {
        /* The entry keeps its key and position; which key a replaced entry
           keeps is implementation-dependent (F&O 4.0, map:put). */
        sxml_status status = sxml_entry_tree_replace_value(
            item_heap,
            &(sxml_entry_tree_replacement){.root = old_map->entry_root,
                                           .entry_stamp = key_node->entry_stamp,
                                           .value = update->value},
            &trees.entry_root);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        trees.key_root = old_map->key_root;
        sxml_map_node_retain(trees.key_root);
        return sxml_persistent_map_make_taking(item_heap, &trees, map);
    }
    /* A new key goes last (XDM 4.0, section 8.2.2, dm:map-put). */
    return sxml_persistent_map_insert(
        item_heap,
        &(sxml_persistent_map_insertion){
            .update = update, .key_hash = search.key_hash, .is_first = false},
        map);
}

/* Removes update->key from the persistent map update->map. */
static sxml_status sxml_persistent_map_remove(sxml_item_heap *item_heap,
                                              const sxml_map_update *update,
                                              sxml_item *map) {
    const sxml_persistent_map *old_map = sxml_persistent_map_of(update->map);
    sxml_key_search search = {.key = update->key,
                              .key_hash = sxml_atomic_item_hash(update->key)};
    const sxml_map_node *key_node =
        sxml_key_tree_find(old_map->key_root, &search);
    if (key_node == NULL) {
        sxml_item_retain(update->map);
        *map = update->map;
        return SXML_STATUS_OK;
    }
    sxml_persistent_map_parts trees = {
        .prefix = old_map->prefix,
        .entry_root = NULL,
        .key_root = NULL,
        .next_entry_stamp = old_map->next_entry_stamp,
        .previous_entry_stamp = old_map->previous_entry_stamp};
    sxml_map_tree_position position = {.tree_kind = SXML_MAP_TREE_KIND_ENTRY,
                                       .entry_stamp = key_node->entry_stamp,
                                       .key_hash = key_node->key_hash};
    sxml_status status = sxml_map_tree_remove(
        item_heap,
        &(sxml_map_tree_removal){.root = old_map->entry_root,
                                 .position = position},
        &trees.entry_root);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    position.tree_kind = SXML_MAP_TREE_KIND_KEY;
    status =
        sxml_map_tree_remove(item_heap,
                             &(sxml_map_tree_removal){.root = old_map->key_root,
                                                      .position = position},
                             &trees.key_root);
    if (status != SXML_STATUS_OK) {
        sxml_map_node_release(trees.entry_root);
        return status;
    }
    return sxml_persistent_map_make_taking(item_heap, &trees, map);
}

/* ---------------------------------------------------------------- Records */

static void sxml_record_cell_release_field_keys(sxml_record_cell *record) {
    if (record->field_keys == NULL) {
        return;
    }
    for (size_t field_index = 0; field_index < record->field_count;
         field_index += 1) {
        sxml_item_release(record->field_keys[field_index]);
    }
    sxml_item_heap_release_bytes(
        record->cell.item_heap,
        (sxml_heap_bytes){.memory = record->field_keys,
                          .byte_count =
                              record->field_count * sizeof(sxml_item)});
    record->field_keys = NULL;
}

static void sxml_record_cell_release_contents(sxml_cell *cell) {
    sxml_record_cell *record = (sxml_record_cell *)cell;
    for (size_t field_index = 0; field_index < record->field_count;
         field_index += 1) {
        sxml_sequence_release(record->field_values[field_index]);
    }
    sxml_record_cell_release_field_keys(record);
}

/* Describes record_type when it is a record type with fields (not
   record(*)). */
static sxml_status sxml_record_type_describe(const sxml_type_registry *registry,
                                             sxml_type_identifier record_type,
                                             sxml_record_type *description) {
    sxml_type_description type_description;
    sxml_status status = sxml_type_registry_describe_type(registry, record_type,
                                                          &type_description);
    if (status != SXML_STATUS_OK ||
        type_description.variety != SXML_TYPE_VARIETY_RECORD ||
        type_description.variety_details.record_type.is_any_record) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *description = type_description.variety_details.record_type;
    return SXML_STATUS_OK;
}

/*
 * Makes the record's field keys, xs:string items of the field names (XDM
 * 4.0, section 8.3.1, dm:make-record), unless it has them. Changes only
 * the cache, not the value.
 */
static sxml_status sxml_record_cell_make_field_keys(sxml_record_cell *record) {
    if (record->field_keys != NULL || record->field_count == 0) {
        return SXML_STATUS_OK;
    }
    sxml_item_heap *item_heap = record->cell.item_heap;
    sxml_record_type record_type;
    sxml_status status =
        sxml_record_type_describe(sxml_item_heap_get_type_registry(item_heap),
                                  record->record_type, &record_type);
    void *memory = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_item_heap_allocate_bytes(
            item_heap,
            (sxml_allocation_request){.byte_count = record->field_count *
                                                    sizeof(sxml_item),
                                      .alignment = alignof(sxml_item)},
            &memory);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_item *field_keys = memory;
    size_t made_count = 0;
    while (status == SXML_STATUS_OK && made_count < record->field_count) {
        sxml_string field_name = {.utf8 = {.bytes = NULL, .byte_count = 0},
                                  .codepoint_count = 0,
                                  .is_ascii = false};
        status = sxml_string_from_utf8(
            record_type.record_fields.record_fields[made_count].field_name,
            &field_name);
        if (status == SXML_STATUS_OK) {
            status = sxml_atomic_item_make(
                item_heap,
                &(sxml_atomic_item_request){
                    .type = sxml_builtin_type_identifier(SXML_TYPE_XS_STRING),
                    .datum = {.datum_kind = SXML_DATUM_KIND_STRING,
                              .datum_details = {.string = field_name}}},
                &field_keys[made_count]);
        }
        if (status == SXML_STATUS_OK) {
            made_count += 1;
        }
    }
    if (status != SXML_STATUS_OK) {
        for (size_t field_index = 0; field_index < made_count;
             field_index += 1) {
            sxml_item_release(field_keys[field_index]);
        }
        sxml_item_heap_release_bytes(
            item_heap, (sxml_heap_bytes){.memory = memory,
                                         .byte_count = record->field_count *
                                                       sizeof(sxml_item)});
        return status;
    }
    record->field_keys = field_keys;
    return SXML_STATUS_OK;
}

sxml_status sxml_record_make(sxml_item_heap *item_heap,
                             const sxml_record_request *request,
                             sxml_item *record) {
    sxml_record_type record_type;
    sxml_status status =
        sxml_record_type_describe(sxml_item_heap_get_type_registry(item_heap),
                                  request->record_type, &record_type);
    size_t field_count = request->field_values.sequence_count;
    if (status == SXML_STATUS_OK &&
        record_type.record_fields.record_field_count != field_count) {
        status = SXML_STATUS_INVALID_ARGUMENT;
    }
    size_t values_byte_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_size_multiply(field_count, sizeof(sxml_sequence),
                                    &values_byte_count);
    }
    size_t cell_byte_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_size_add(sizeof(sxml_record_cell), values_byte_count,
                               &cell_byte_count);
    }
    sxml_cell *cell = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_item_heap_allocate_cell(
            item_heap,
            &(sxml_cell_request){.cell_class = &sxml_record_cell_class,
                                 .byte_count = cell_byte_count,
                                 .alignment = alignof(sxml_record_cell)},
            &cell);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_record_cell *record_cell = (sxml_record_cell *)cell;
    record_cell->record_type = request->record_type;
    record_cell->field_count = field_count;
    record_cell->field_keys = NULL;
    for (size_t field_index = 0; field_index < field_count; field_index += 1) {
        sxml_sequence value = request->field_values.sequences[field_index];
        sxml_sequence_retain(value);
        record_cell->field_values[field_index] = value;
    }
    *record = sxml_map_item_from_cell(cell, request->record_type);
    return SXML_STATUS_OK;
}

sxml_status sxml_record_get_field_value(sxml_item record, size_t field_index,
                                        sxml_sequence *value) {
    if (sxml_map_get_variety(record) != SXML_MAP_VARIETY_RECORD) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const sxml_record_cell *record_cell = sxml_record_cell_of(record);
    if (field_index >= record_cell->field_count) {
        return SXML_STATUS_INDEX_OUT_OF_RANGE;
    }
    *value = record_cell->field_values[field_index];
    return SXML_STATUS_OK;
}

/* True for keys that can be atomic-equal to a field name: the string
   family (F&O 4.0, section 2.2.1). */
static bool sxml_key_is_string(sxml_item key) {
    switch (sxml_atomic_item_get_primitive_type(key).index) {
    case SXML_TYPE_XS_STRING:
    case SXML_TYPE_XS_ANY_URI:
    case SXML_TYPE_XS_UNTYPED_ATOMIC:
        return true;
    default:
        return false;
    }
}

/* Finds key among the record's fields through the registry's shared
   field index (D7: records share their key "shape"). */
static bool sxml_record_find_field(const sxml_record_cell *record,
                                   sxml_item key, size_t *field_index) {
    sxml_atomic_datum datum;
    if (!sxml_key_is_string(key) ||
        sxml_atomic_item_get_datum(key, &datum) != SXML_STATUS_OK) {
        return false;
    }
    return sxml_type_registry_find_record_field(
        sxml_item_heap_get_type_registry(record->cell.item_heap),
        (sxml_record_field_query){.record_type = record->record_type,
                                  .field_name =
                                      datum.datum_details.string.utf8},
        field_index);
}

/* ------------------------------------------------------- Reading maps */

static size_t sxml_persistent_prefix_size(const sxml_persistent_map *map) {
    return map->prefix == NULL ? 0 : map->prefix->entry_count;
}

/* Translate an entry position after removals back to the flat block. */
static size_t edited_block_base_index(const sxml_map_block_edits *block, size_t index) {
    for (size_t edit_index = 0; edit_index < block->count && block->edits[edit_index].index <= index; ++edit_index) {
        index += block->edits[edit_index].is_removal;
    }
    return index;
}

static sxml_map_entry edited_block_entry(const sxml_map_block_edits *block, size_t index) {
    const size_t base_index = edited_block_base_index(block, index);
    sxml_map_entry entry = block->base->entries[base_index];
    for (size_t edit_index = 0; edit_index < block->count && block->edits[edit_index].index <= base_index; ++edit_index) {
        if (block->edits[edit_index].index == base_index) {
            entry.value = block->edits[edit_index].value;
            break;
        }
    }
    return entry;
}

sxml_status sxml_map_get_size(sxml_item map, size_t *map_entry_count) {
    switch (sxml_map_get_variety(map)) {
    case SXML_MAP_VARIETY_ENTRY_BLOCK:
        *map_entry_count = sxml_entry_block_of(map)->entry_count;
        return SXML_STATUS_OK;
    case SXML_MAP_VARIETY_EDITED_BLOCK: {
        const sxml_map_block_edits *block = sxml_edited_block_of(map);
        *map_entry_count = block->base->entry_count - block->removed_count;
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_PERSISTENT_MAP: {
        const sxml_persistent_map *stored = sxml_persistent_map_of(map);
        *map_entry_count = sxml_persistent_prefix_size(stored) +
                           sxml_map_node_get_entry_count(stored->entry_root);
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_RECORD:
        *map_entry_count = sxml_record_cell_of(map)->field_count;
        return SXML_STATUS_OK;
    case SXML_MAP_VARIETY_NOT_A_MAP:
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

/* The entry of a record at a field index below its field count. */
static sxml_status sxml_record_get_entry(sxml_record_cell *record,
                                         size_t field_index,
                                         sxml_map_entry *entry) {
    sxml_status status = sxml_record_cell_make_field_keys(record);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    *entry = (sxml_map_entry){.key = record->field_keys[field_index],
                              .value = record->field_values[field_index]};
    return SXML_STATUS_OK;
}

sxml_status sxml_map_entry_cursor_start(sxml_item map, sxml_map_entry_cursor *cursor) {
    cursor->entries = NULL;
    cursor->record = NULL;
    cursor->edited_block = NULL;
    cursor->index = 0;
    cursor->prefix_count = 0;
    cursor->next_tree = NULL;
    cursor->depth = 0;
    switch (sxml_map_get_variety(map)) {
    case SXML_MAP_VARIETY_ENTRY_BLOCK: {
        const sxml_entry_block *block = sxml_entry_block_of(map);
        cursor->entries = block->entries;
        cursor->prefix_count = block->entry_count;
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_EDITED_BLOCK:
        cursor->edited_block = sxml_edited_block_of(map);
        cursor->prefix_count = cursor->edited_block->base->entry_count - cursor->edited_block->removed_count;
        return SXML_STATUS_OK;
    case SXML_MAP_VARIETY_PERSISTENT_MAP: {
        const sxml_persistent_map *stored = sxml_persistent_map_of(map);
        if (stored->prefix != NULL) {
            cursor->entries = stored->prefix->entries;
            cursor->prefix_count = stored->prefix->entry_count;
        }
        cursor->next_tree = stored->entry_root;
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_RECORD:
        cursor->record = sxml_record_cell_of(map);
        cursor->prefix_count = cursor->record->field_count;
        return SXML_STATUS_OK;
    case SXML_MAP_VARIETY_NOT_A_MAP:
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

sxml_status sxml_map_entry_cursor_next(sxml_map_entry_cursor *cursor, sxml_map_entry_step *step) {
    if (cursor->index < cursor->prefix_count) {
        step->has_entry = true;
        if (cursor->record != NULL) {
            return sxml_record_get_entry(cursor->record, cursor->index++, &step->entry);
        }
        const size_t index = cursor->index++;
        step->entry = cursor->edited_block == NULL ? cursor->entries[index]
                                                   : edited_block_entry(cursor->edited_block, index);
        return SXML_STATUS_OK;
    }
    while (cursor->next_tree != NULL) {
        if (cursor->depth == SXML_MAP_CURSOR_PATH_CAPACITY) {
            return SXML_STATUS_LIMIT_EXCEEDED;
        }
        cursor->path[cursor->depth++] = cursor->next_tree;
        cursor->next_tree = cursor->next_tree->left;
    }
    step->has_entry = cursor->depth != 0;
    if (step->has_entry) {
        const sxml_map_node *node = cursor->path[--cursor->depth];
        step->entry = node->entry;
        cursor->next_tree = node->right;
    }
    return SXML_STATUS_OK;
}

sxml_status sxml_map_get_entry(sxml_item map, size_t entry_index,
                               sxml_map_entry *entry) {
    size_t entry_count = 0;
    sxml_status status = sxml_map_get_size(map, &entry_count);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (entry_index >= entry_count) {
        return SXML_STATUS_INDEX_OUT_OF_RANGE;
    }
    switch (sxml_map_get_variety(map)) {
    case SXML_MAP_VARIETY_ENTRY_BLOCK:
        *entry = sxml_entry_block_of(map)->entries[entry_index];
        return SXML_STATUS_OK;
    case SXML_MAP_VARIETY_EDITED_BLOCK:
        *entry = edited_block_entry(sxml_edited_block_of(map), entry_index);
        return SXML_STATUS_OK;
    case SXML_MAP_VARIETY_PERSISTENT_MAP: {
        const sxml_persistent_map *stored = sxml_persistent_map_of(map);
        const size_t prefix_size = sxml_persistent_prefix_size(stored);
        *entry = entry_index < prefix_size
            ? stored->prefix->entries[entry_index]
            : sxml_entry_tree_get_node(stored->entry_root, entry_index - prefix_size)->entry;
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_RECORD:
        /* May make the field keys: the heap's failures (P3). */
        return sxml_record_get_entry(sxml_record_cell_of(map), entry_index,
                                     entry);
    case SXML_MAP_VARIETY_NOT_A_MAP:
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

static const sxml_map_lookup sxml_map_lookup_not_found = {
    .is_found = false,
    .entry_index = 0,
    .entry = {.key = {.representation = 0}, .value = {{.representation = 0}}},
};

static sxml_map_lookup find_in_edited_block(const sxml_map_block_edits *block, sxml_item key) {
    const sxml_key_search search = {.key = key, .key_hash = sxml_atomic_item_hash(key)};
    size_t base_index;
    if (!sxml_entry_block_find(block->base, &search, &base_index)) {
        return sxml_map_lookup_not_found;
    }
    sxml_map_lookup lookup = {.is_found = true, .entry_index = base_index,
                              .entry = block->base->entries[base_index]};
    for (size_t edit_index = 0; edit_index < block->count && block->edits[edit_index].index <= base_index; ++edit_index) {
        const sxml_map_block_edit change = block->edits[edit_index];
        if (change.index == base_index) {
            if (change.is_removal) {
                return sxml_map_lookup_not_found;
            }
            lookup.entry.value = change.value;
            break;
        }
        lookup.entry_index -= change.is_removal;
    }
    return lookup;
}

static bool sxml_persistent_prefix_contains(const sxml_persistent_map *map, sxml_item key) {
    if (map->prefix == NULL) {
        return false;
    }
    const sxml_key_search search = {.key = key, .key_hash = sxml_atomic_item_hash(key)};
    size_t index;
    return sxml_entry_block_find(map->prefix, &search, &index);
}

sxml_status sxml_map_find(sxml_item map, sxml_item key,
                          sxml_map_lookup *lookup) {
    switch (sxml_map_get_variety(map)) {
    case SXML_MAP_VARIETY_ENTRY_BLOCK: {
        const sxml_entry_block *block = sxml_entry_block_of(map);
        sxml_key_search search = {.key = key, .key_hash = 0};
        if (block->hash_slots != NULL) {
            search.key_hash = sxml_atomic_item_hash(key);
        }
        size_t entry_index = 0;
        if (!sxml_entry_block_find(block, &search, &entry_index)) {
            *lookup = sxml_map_lookup_not_found;
            return SXML_STATUS_OK;
        }
        *lookup = (sxml_map_lookup){.is_found = true,
                                    .entry_index = entry_index,
                                    .entry = block->entries[entry_index]};
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_EDITED_BLOCK:
        *lookup = find_in_edited_block(sxml_edited_block_of(map), key);
        return SXML_STATUS_OK;
    case SXML_MAP_VARIETY_PERSISTENT_MAP: {
        const sxml_persistent_map *persistent_map = sxml_persistent_map_of(map);
        const sxml_key_search search = {.key = key, .key_hash = sxml_atomic_item_hash(key)};
        const sxml_map_node *key_node = sxml_key_tree_find(persistent_map->key_root, &search);
        if (key_node == NULL) {
            size_t index;
            const sxml_entry_block *prefix = persistent_map->prefix;
            *lookup = prefix != NULL && sxml_entry_block_find(prefix, &search, &index)
                ? (sxml_map_lookup){.is_found = true, .entry_index = index, .entry = prefix->entries[index]}
                : sxml_map_lookup_not_found;
            return SXML_STATUS_OK;
        }
        sxml_entry_tree_position position = sxml_entry_tree_find_stamp(
            persistent_map->entry_root, key_node->entry_stamp);
        if (position.node == NULL) {
            /* Not reached: both trees hold the same stamps. */
            *lookup = sxml_map_lookup_not_found;
            return SXML_STATUS_OK;
        }
        *lookup = (sxml_map_lookup){.is_found = true,
                                    .entry_index = sxml_persistent_prefix_size(persistent_map) + position.entry_index,
                                    .entry = position.node->entry};
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_RECORD: {
        sxml_record_cell *record = sxml_record_cell_of(map);
        size_t field_index = 0;
        if (!sxml_record_find_field(record, key, &field_index)) {
            *lookup = sxml_map_lookup_not_found;
            return SXML_STATUS_OK;
        }
        sxml_map_entry entry;
        sxml_status status = sxml_record_get_entry(record, field_index, &entry);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        *lookup = (sxml_map_lookup){
            .is_found = true, .entry_index = field_index, .entry = entry};
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_NOT_A_MAP:
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

typedef struct sxml_string_key_search {
    sxml_byte_view utf8;
    uint64_t key_hash;
} sxml_string_key_search;

static bool sxml_entry_block_find_string(const sxml_entry_block *block,
                                         const sxml_string_key_search *search,
                                         size_t *entry_index) {
    if (block->hash_slots == NULL) {
        for (size_t index = 0; index < block->entry_count; index += 1) {
            if (sxml_atomic_item_equals_string_bytes(
                    block->entries[index].key, search->utf8)) {
                *entry_index = index;
                return true;
            }
        }
        return false;
    }
    const size_t slot_mask = block->hash_slot_count - 1U;
    for (size_t slot_index = (size_t)search->key_hash & slot_mask;;
         slot_index = (slot_index + 1U) & slot_mask) {
        const sxml_hash_slot *slot = &block->hash_slots[slot_index];
        if (slot->entry_number == 0) {
            return false;
        }
        const size_t candidate = slot->entry_number - 1U;
        if (slot->key_hash == search->key_hash &&
            sxml_atomic_item_equals_string_bytes(block->entries[candidate].key,
                                                 search->utf8)) {
            *entry_index = candidate;
            return true;
        }
    }
}

static bool sxml_key_tree_has_string(const sxml_map_node *root,
                                     const sxml_string_key_search *search) {
    const sxml_map_node *pending_subtrees[SXML_MAP_TREE_PATH_CAPACITY];
    size_t pending_subtree_count = 0;
    const sxml_map_node *node = root;
    for (;;) {
        if (node == NULL) {
            if (pending_subtree_count == 0) {
                return false;
            }
            pending_subtree_count -= 1U;
            node = pending_subtrees[pending_subtree_count];
        } else if (search->key_hash < node->key_hash) {
            node = node->left;
        } else if (search->key_hash > node->key_hash) {
            node = node->right;
        } else if (sxml_atomic_item_equals_string_bytes(node->entry.key,
                                                        search->utf8)) {
            return true;
        } else if (pending_subtree_count == SXML_MAP_TREE_PATH_CAPACITY) {
            return false;
        } else {
            pending_subtrees[pending_subtree_count] = node->right;
            pending_subtree_count += 1U;
            node = node->left;
        }
    }
}

sxml_status sxml_map_has_string_key(sxml_item map, sxml_byte_view utf8,
                                    sxml_map_string_lookup *lookup) {
    *lookup = (sxml_map_string_lookup){.is_found = false};
    const sxml_map_variety variety = sxml_map_get_variety(map);
    switch (variety) {
    case SXML_MAP_VARIETY_ENTRY_BLOCK: {
        const sxml_entry_block *block = sxml_entry_block_of(map);
        sxml_string_key_search search = {.utf8 = utf8, .key_hash = 0};
        if (block->hash_slots != NULL) {
            search.key_hash = sxml_atomic_string_hash(utf8);
        }
        size_t entry_index = 0;
        lookup->is_found =
            sxml_entry_block_find_string(block, &search, &entry_index);
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_EDITED_BLOCK: {
        const sxml_map_block_edits *edited = sxml_edited_block_of(map);
        const sxml_string_key_search search = {
            .utf8 = utf8, .key_hash = sxml_atomic_string_hash(utf8)};
        size_t base_index = 0;
        if (!sxml_entry_block_find_string(edited->base, &search, &base_index)) {
            return SXML_STATUS_OK;
        }
        for (size_t edit_index = 0;
             edit_index < edited->count &&
             edited->edits[edit_index].index <= base_index;
             edit_index += 1) {
            if (edited->edits[edit_index].index == base_index) {
                lookup->is_found = !edited->edits[edit_index].is_removal;
                return SXML_STATUS_OK;
            }
        }
        lookup->is_found = true;
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_PERSISTENT_MAP: {
        const sxml_persistent_map *stored = sxml_persistent_map_of(map);
        const sxml_string_key_search search = {
            .utf8 = utf8, .key_hash = sxml_atomic_string_hash(utf8)};
        size_t entry_index = 0;
        lookup->is_found =
            sxml_key_tree_has_string(stored->key_root, &search) ||
            (stored->prefix != NULL &&
             sxml_entry_block_find_string(stored->prefix, &search,
                                          &entry_index));
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_RECORD: {
        const sxml_record_cell *record = sxml_record_cell_of(map);
        size_t field_index = 0;
        lookup->is_found = sxml_type_registry_find_record_field(
            sxml_item_heap_get_type_registry(record->cell.item_heap),
            (sxml_record_field_query){.record_type = record->record_type,
                                      .field_name = utf8},
            &field_index);
        return SXML_STATUS_OK;
    }
    case SXML_MAP_VARIETY_NOT_A_MAP:
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    return SXML_STATUS_INVALID_ARGUMENT;
}

sxml_status sxml_map_has_key(sxml_item map, sxml_item key, sxml_map_key_presence *presence) {
    bool found = false;
    if (sxml_map_get_variety(map) == SXML_MAP_VARIETY_PERSISTENT_MAP) {
        const sxml_persistent_map *stored = sxml_persistent_map_of(map);
        const sxml_key_search search = {.key = key, .key_hash = sxml_atomic_item_hash(key)};
        size_t index;
        found = sxml_key_tree_find(stored->key_root, &search) != NULL ||
                (stored->prefix != NULL && sxml_entry_block_find(stored->prefix, &search, &index));
    } else {
        sxml_map_lookup lookup;
        const sxml_status status = sxml_map_find(map, key, &lookup);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        found = lookup.is_found;
    }
    *presence = found ? SXML_MAP_KEY_PRESENT : SXML_MAP_KEY_ABSENT;
    return SXML_STATUS_OK;
}

static bool sxml_mark_integer_key(sxml_item item, sxml_integer_key_marks marks) {
    if (item.representation != SXML_ITEM_REPRESENTATION_INTEGER) {
        return false;
    }
    if (item.payload.integer > 0 && (uint64_t)item.payload.integer <= marks.key_limit) {
        const size_t index = (size_t)item.payload.integer - 1;
        marks.words[index / 64] |= UINT64_C(1) << (index % 64);
    }
    return true;
}

static bool sxml_mark_integer_block(const sxml_entry_block *block, sxml_integer_key_marks marks) {
    for (size_t index = 0; index < block->entry_count; ++index) {
        if (!sxml_mark_integer_key(block->entries[index].key, marks)) {
            return false;
        }
    }
    return true;
}

bool sxml_map_mark_integer_keys(sxml_item map, sxml_integer_key_marks marks) {
    const sxml_map_variety variety = sxml_map_get_variety(map);
    if (variety == SXML_MAP_VARIETY_ENTRY_BLOCK) {
        return sxml_mark_integer_block(sxml_entry_block_of(map), marks);
    }
    if (variety != SXML_MAP_VARIETY_PERSISTENT_MAP) {
        return false;
    }
    const sxml_persistent_map *stored = sxml_persistent_map_of(map);
    if (stored->prefix != NULL && !sxml_mark_integer_block(stored->prefix, marks)) {
        return false;
    }
    const sxml_map_node *pending[SXML_MAP_TREE_PATH_CAPACITY];
    size_t count = 0;
    const sxml_map_node *node = stored->key_root;
    while (node != NULL || count != 0) {
        if (node == NULL) {
            node = pending[--count];
            continue;
        }
        if (!sxml_mark_integer_key(node->entry.key, marks)) {
            return false;
        }
        if (node->right != NULL && count == SXML_MAP_TREE_PATH_CAPACITY) {
            return false;
        }
        if (node->right != NULL) {
            pending[count++] = node->right;
        }
        node = node->left;
    }
    return true;
}

/* ------------------------------------------------------- Changing maps */

/* A change to a small map, whose result is an entry block. */
typedef struct sxml_small_map_change {
    const sxml_map_update *update;
    /* Where update->key is in update->map. */
    sxml_map_lookup lookup;
    bool is_removal;
} sxml_small_map_change;

/* Copies the entries of a small map with the change into a new block. */
static sxml_status
sxml_small_map_change_apply(sxml_item_heap *item_heap,
                            const sxml_small_map_change *change,
                            sxml_item *map) {
    sxml_map_entry entries[SXML_MAP_SMALL_ENTRY_COUNT];
    size_t entry_count = 0;
    size_t old_entry_count = 0;
    sxml_status status =
        sxml_map_get_size(change->update->map, &old_entry_count);
    for (size_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < old_entry_count;
         entry_index += 1) {
        sxml_map_entry entry;
        status = sxml_map_get_entry(change->update->map, entry_index, &entry);
        bool is_changed = change->lookup.is_found &&
                          entry_index == change->lookup.entry_index;
        if (status != SXML_STATUS_OK || (is_changed && change->is_removal)) {
            continue;
        }
        if (is_changed) {
            /* The entry keeps its key and position (F&O 4.0, map:put). */
            entry.value = change->update->value;
        }
        entries[entry_count] = entry;
        entry_count += 1;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!change->lookup.is_found && !change->is_removal) {
        entries[entry_count] = (sxml_map_entry){.key = change->update->key,
                                                .value = change->update->value};
        entry_count += 1;
    }
    return sxml_map_make(
        item_heap,
        &(sxml_map_request){.map_entries = {.map_entries = entries,
                                            .map_entry_count = entry_count},
                            .duplicate_key_policy =
                                SXML_DUPLICATE_KEY_POLICY_USE_FIRST,
                            .error_record = NULL},
        map);
}

enum { SXML_MAP_MAXIMUM_BLOCK_EDITS = 8 };

/* A change to the live key lookup found in a flat map of variety. */
typedef struct sxml_flat_map_edit {
    const sxml_map_change *change;
    const sxml_map_lookup *lookup;
    sxml_map_variety variety;
} sxml_flat_map_edit;

/* The edited map, written only when status is SXML_STATUS_OK. */
typedef struct sxml_flat_map_edit_result {
    sxml_item map;
    sxml_status status;
} sxml_flat_map_edit_result;

/* Keep a short set of changes over the shared block. Once it fills, the
   ordinary persistent trees can absorb the changes and any later edits.
   False when the edits would not fit; otherwise writes *result. */
static bool try_edit_flat_map(sxml_item_heap *heap, const sxml_flat_map_edit *request,
                              sxml_flat_map_edit_result *result) {
    const sxml_map_change *change = request->change;
    const sxml_map_lookup *lookup = request->lookup;
    const sxml_map_variety variety = request->variety;
    sxml_status *status = &result->status;
    const sxml_map_block_edits *previous = variety == SXML_MAP_VARIETY_EDITED_BLOCK
        ? sxml_edited_block_of(change->update->map) : NULL;
    sxml_entry_block *base = previous == NULL ? sxml_entry_block_of(change->update->map) : previous->base;
    const size_t old_count = previous == NULL ? 0 : previous->count;
    const size_t base_index = previous == NULL ? lookup->entry_index
        : edited_block_base_index(previous, lookup->entry_index);
    size_t edit = 0;
    while (edit < old_count && previous->edits[edit].index < base_index) {
        ++edit;
    }
    const bool is_new = edit == old_count || previous->edits[edit].index != base_index;
    const size_t count = old_count + is_new;
    if (count > SXML_MAP_MAXIMUM_BLOCK_EDITS) {
        return false;
    }
    sxml_cell *cell = NULL;
    *status = sxml_item_heap_allocate_cell(
        heap, &(sxml_cell_request){.cell_class = &sxml_edited_block_class,
            .byte_count = sizeof(sxml_map_block_edits) + count * sizeof(sxml_map_block_edit),
            .alignment = alignof(sxml_map_block_edits)}, &cell);
    if (*status != SXML_STATUS_OK) {
        return true;
    }
    const bool is_removal = change->change_kind == SXML_MAP_CHANGE_KIND_REMOVE;
    sxml_map_block_edits *block = (sxml_map_block_edits *)cell;
    block->base = base;
    sxml_cell_retain(&base->cell);
    block->count = count;
    /* lookup found a live key, so we are never replacing an earlier removal. */
    block->removed_count = (previous == NULL ? 0 : previous->removed_count) + is_removal;
    if (edit != 0) {
        memcpy(block->edits, previous->edits, edit * sizeof(*block->edits));
    }
    block->edits[edit] = (sxml_map_block_edit){.index = base_index, .is_removal = is_removal,
        .value = is_removal ? sxml_sequence_empty() : change->update->value};
    if (edit + 1 < count) {
        memcpy(block->edits + edit + 1, previous->edits + edit + !is_new,
               (count - edit - 1) * sizeof(*block->edits));
    }
    for (size_t index = 0; index < count; ++index) {
        sxml_sequence_retain(block->edits[index].value);
    }
    result->map = sxml_map_item_from_cell(cell, sxml_builtin_type_identifier(SXML_TYPE_MAP));
    return true;
}

static sxml_status sxml_map_change_apply(sxml_item_heap *item_heap,
                                         const sxml_map_change *change,
                                         sxml_item *map) {
    const sxml_map_update *update = change->update;
    const sxml_map_variety variety = sxml_map_get_variety(update->map);
    if (variety == SXML_MAP_VARIETY_NOT_A_MAP || !sxml_item_is_atomic(update->key)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const bool is_removal = change->change_kind == SXML_MAP_CHANGE_KIND_REMOVE;
    const bool keeps_existing = change->change_kind == SXML_MAP_CHANGE_KIND_PUT_IF_ABSENT;
    if (variety == SXML_MAP_VARIETY_PERSISTENT_MAP) {
        if (!sxml_persistent_prefix_contains(sxml_persistent_map_of(update->map), update->key)) {
            return is_removal ? sxml_persistent_map_remove(item_heap, update, map)
                              : sxml_persistent_map_put(item_heap, change, map);
        }
        if (keeps_existing) {
            sxml_item_retain(update->map);
            *map = update->map;
            return SXML_STATUS_OK;
        }
        /* Replacing or removing a prefix entry requires a writable tree. */
    }
    sxml_map_lookup lookup;
    sxml_status status = sxml_map_find(update->map, update->key, &lookup);
    size_t entry_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_map_get_size(update->map, &entry_count);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if ((is_removal && !lookup.is_found) || (keeps_existing && lookup.is_found)) {
        sxml_item_retain(update->map);
        *map = update->map;
        return SXML_STATUS_OK;
    }
    sxml_flat_map_edit_result edited;
    if (lookup.is_found &&
        (variety == SXML_MAP_VARIETY_EDITED_BLOCK ||
         (variety == SXML_MAP_VARIETY_ENTRY_BLOCK && entry_count >= 64)) &&
        try_edit_flat_map(item_heap,
                          &(sxml_flat_map_edit){.change = change, .lookup = &lookup, .variety = variety},
                          &edited)) {
        if (edited.status == SXML_STATUS_OK) {
            *map = edited.map;
        }
        return edited.status;
    }
    size_t result_count = entry_count;
    if (is_removal) {
        result_count -= 1;
    } else if (!lookup.is_found) {
        result_count += 1;
    }
    if (result_count <= SXML_MAP_SMALL_ENTRY_COUNT) {
        return sxml_small_map_change_apply(
            item_heap,
            &(sxml_small_map_change){
                .update = update, .lookup = lookup, .is_removal = is_removal},
            map);
    }
    sxml_item persistent_map = {.representation = 0};
    if (!is_removal && !lookup.is_found && variety == SXML_MAP_VARIETY_ENTRY_BLOCK && entry_count >= 64) {
        status = sxml_persistent_map_make_taking(item_heap,
            &(sxml_persistent_map_parts){.prefix = sxml_entry_block_of(update->map),
                                        .next_entry_stamp = SXML_MAP_MIDDLE_ENTRY_STAMP,
                                        .previous_entry_stamp = SXML_MAP_MIDDLE_ENTRY_STAMP - 1},
            &persistent_map);
    } else {
        status = sxml_persistent_map_make_from(item_heap, update->map, &persistent_map);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_update persistent_update = *update;
    persistent_update.map = persistent_map;
    status =
        is_removal
            ? sxml_persistent_map_remove(item_heap, &persistent_update, map)
            : sxml_persistent_map_put(item_heap,
                  &(sxml_map_change){.update = &persistent_update, .change_kind = change->change_kind}, map);
    sxml_item_release(persistent_map);
    return status;
}

sxml_status sxml_map_put(sxml_item_heap *item_heap,
                         const sxml_map_update *update, sxml_item *map) {
    /* XDM 4.0, section 8.2.2 (dm:map-put): the result is a map, even from
       a record. */
    return sxml_map_change_apply(
        item_heap,
        &(sxml_map_change){.update = update,
                           .change_kind = SXML_MAP_CHANGE_KIND_PUT},
        map);
}

sxml_status sxml_map_put_if_absent(sxml_item_heap *item_heap,
                                   const sxml_map_update *update, sxml_item *map) {
    return sxml_map_change_apply(
        item_heap,
        &(sxml_map_change){.update = update,
                           .change_kind = SXML_MAP_CHANGE_KIND_PUT_IF_ABSENT},
        map);
}

bool sxml_map_has_private_assembly(sxml_item_heap *heap, sxml_item map) {
    const sxml_map_variety variety = sxml_map_get_variety(map);
    if (variety != SXML_MAP_VARIETY_PERSISTENT_MAP && variety != SXML_MAP_VARIETY_ENTRY_BLOCK) {
        return false;
    }
    const sxml_cell *cell = sxml_item_get_cell(map);
    return cell->state.reference_count == 1 && cell->item_heap == heap;
}

/* Grow private insertion-order blocks geometrically. Published blocks
   remain immutable when their reference count is greater than one. */
static sxml_status grow_private_entry_block(sxml_item_heap *heap, sxml_item *map, size_t capacity) {
    const sxml_entry_block *old = sxml_entry_block_of(*map);
    sxml_entry_block *block = NULL;
    const sxml_status status = sxml_entry_block_allocate(heap, capacity, &block);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    for (size_t index = 0; index < old->entry_count; ++index) {
        const sxml_map_entry entry = old->entries[index];
        sxml_map_entry_retain(entry);
        block->entries[index] = entry;
        if (block->hash_slots != NULL) {
            const sxml_key_search search = {.key = entry.key, .key_hash = sxml_atomic_item_hash(entry.key)};
            sxml_entry_block_index_entry(block, &search, index);
        }
    }
    block->entry_count = old->entry_count;
    sxml_item_release(*map);
    *map = sxml_map_item_from_cell(&block->cell, sxml_builtin_type_identifier(SXML_TYPE_MAP));
    return SXML_STATUS_OK;
}

sxml_status sxml_map_assembly_put(sxml_item_heap *item_heap, sxml_item *map,
                                  const sxml_map_assembly_entry *entry_to_put) {
    const sxml_item key = entry_to_put->key;
    const sxml_sequence value = entry_to_put->value;
    const bool keeps_existing = entry_to_put->existing_entry == SXML_MAP_EXISTING_ENTRY_KEPT;
    sxml_map_variety variety = sxml_map_get_variety(*map);
    if (variety == SXML_MAP_VARIETY_ENTRY_BLOCK && sxml_item_is_atomic(key) &&
        sxml_map_has_private_assembly(item_heap, *map)) {
        sxml_entry_block *block = sxml_entry_block_of(*map);
        const size_t capacity = (block->cell.byte_count - sizeof(*block)) / sizeof(*block->entries);
        const sxml_map_request request = {.duplicate_key_policy = keeps_existing
            ? SXML_DUPLICATE_KEY_POLICY_USE_FIRST : SXML_DUPLICATE_KEY_POLICY_USE_LAST};
        const sxml_map_entry entry = {.key = key, .value = value};
        if (block->entry_count < capacity) {
            return sxml_entry_block_add(block, &request, entry);
        }
        const sxml_key_search search = {.key = key,
            .key_hash = block->hash_slots == NULL ? 0 : sxml_atomic_item_hash(key)};
        size_t index;
        if (sxml_entry_block_find(block, &search, &index)) {
            if (!keeps_existing) {
                sxml_sequence_retain(value);
                sxml_sequence_release(block->entries[index].value);
                block->entries[index].value = value;
            }
            return SXML_STATUS_OK;
        }
        if (capacity < 32768) {
            const size_t next = capacity < SXML_MAP_SMALL_ENTRY_COUNT ? SXML_MAP_SMALL_ENTRY_COUNT : capacity * 2;
            const sxml_status status = grow_private_entry_block(item_heap, map, next);
            if (status == SXML_STATUS_OK) {
                return sxml_entry_block_add(sxml_entry_block_of(*map), &request, entry);
            }
            if (status != SXML_STATUS_LIMIT_EXCEEDED) {
                return status;
            }
        }
        /* Promote once while the map is private. Keeping the full block as
           a prefix would copy the published map on edits to any prefix key. */
        sxml_item persistent;
        const sxml_status status = sxml_persistent_map_make_from(item_heap, *map, &persistent);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_item_release(*map);
        *map = persistent;
        variety = SXML_MAP_VARIETY_PERSISTENT_MAP;
    }
    if (variety == SXML_MAP_VARIETY_PERSISTENT_MAP && sxml_item_is_atomic(key)) {
        sxml_persistent_map *accumulator = sxml_persistent_map_of(*map);
        if (accumulator->cell.state.reference_count == 1 && accumulator->cell.item_heap == item_heap) {
            const sxml_key_search search = {.key = key, .key_hash = sxml_atomic_item_hash(key)};
            const sxml_map_node *existing = sxml_key_tree_find(accumulator->key_root, &search);
            size_t prefix_index;
            const bool prefix_has_key = existing == NULL && accumulator->prefix != NULL &&
                sxml_entry_block_find(accumulator->prefix, &search, &prefix_index);
            if (existing == NULL && !prefix_has_key) {
                sxml_map_tree_insertion insertion = {
                    .tree_kind = SXML_MAP_TREE_KIND_ENTRY,
                    .root = accumulator->entry_root,
                    .parts = {.entry = {.key = key, .value = value},
                              .entry_stamp = accumulator->next_entry_stamp, .key_hash = search.key_hash},
                    .edits_unshared_nodes = true};
                sxml_map_node *root = NULL;
                sxml_status status = sxml_map_tree_insert(item_heap, &insertion, &root);
                if (status != SXML_STATUS_OK) {
                    return status;
                }
                sxml_map_node_release(accumulator->entry_root);
                accumulator->entry_root = root;
                insertion.tree_kind = SXML_MAP_TREE_KIND_KEY;
                insertion.root = accumulator->key_root;
                insertion.parts.entry.value = sxml_sequence_empty();
                status = sxml_map_tree_insert(item_heap, &insertion, &root);
                if (status == SXML_STATUS_OK) {
                    sxml_map_node_release(accumulator->key_root);
                    accumulator->key_root = root;
                    accumulator->next_entry_stamp += 1;
                }
                return status;
            }
            if (keeps_existing) {
                return SXML_STATUS_OK;
            }
        }
    }
    const sxml_map_update update = {.map = *map, .key = key, .value = value};
    sxml_item result = {0};
    const sxml_status status = keeps_existing ? sxml_map_put_if_absent(item_heap, &update, &result)
                                              : sxml_map_put(item_heap, &update, &result);
    if (status == SXML_STATUS_OK) {
        sxml_item_release(*map);
        *map = result;
    }
    return status;
}

sxml_status sxml_map_remove(sxml_item_heap *item_heap,
                            const sxml_map_update *update, sxml_item *map) {
    return sxml_map_change_apply(
        item_heap,
        &(sxml_map_change){.update = update,
                           .change_kind = SXML_MAP_CHANGE_KIND_REMOVE},
        map);
}

/* Copies the small map update->map with update's entry first and without
   lookup's entry (the one with update->key, if any) into a new block. */
static sxml_status
sxml_small_map_put_first(sxml_item_heap *item_heap,
                         const sxml_small_map_change *change,
                         sxml_item *map) {
    sxml_map_entry entries[SXML_MAP_SMALL_ENTRY_COUNT];
    entries[0] = (sxml_map_entry){.key = change->update->key,
                                  .value = change->update->value};
    size_t entry_count = 1;
    size_t old_entry_count = 0;
    sxml_status status =
        sxml_map_get_size(change->update->map, &old_entry_count);
    for (size_t entry_index = 0;
         status == SXML_STATUS_OK && entry_index < old_entry_count;
         entry_index += 1) {
        if (change->lookup.is_found &&
            entry_index == change->lookup.entry_index) {
            continue;
        }
        status = sxml_map_get_entry(change->update->map, entry_index,
                                    &entries[entry_count]);
        entry_count += 1;
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    return sxml_map_make(
        item_heap,
        &(sxml_map_request){.map_entries = {.map_entries = entries,
                                            .map_entry_count = entry_count},
                            .duplicate_key_policy =
                                SXML_DUPLICATE_KEY_POLICY_USE_FIRST,
                            .error_record = NULL},
        map);
}

/* sxml_map_put_first on a persistent map. */
static sxml_status sxml_persistent_map_put_first(sxml_item_heap *item_heap,
                                                 const sxml_map_update *update,
                                                 sxml_item *map) {
    sxml_item without_key = {.representation = 0};
    sxml_status status =
        sxml_persistent_map_remove(item_heap, update, &without_key);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_update insertion_update = *update;
    insertion_update.map = without_key;
    status = sxml_persistent_map_insert(
        item_heap,
        &(sxml_persistent_map_insertion){
            .update = &insertion_update,
            .key_hash = sxml_atomic_item_hash(update->key),
            .is_first = true},
        map);
    sxml_item_release(without_key);
    return status;
}

sxml_status sxml_map_put_first(sxml_item_heap *item_heap,
                               const sxml_map_update *update,
                               sxml_item *map) {
    const sxml_map_variety variety = sxml_map_get_variety(update->map);
    if (variety == SXML_MAP_VARIETY_NOT_A_MAP || !sxml_item_is_atomic(update->key)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (variety == SXML_MAP_VARIETY_PERSISTENT_MAP &&
        sxml_persistent_map_of(update->map)->prefix == NULL) {
        return sxml_persistent_map_put_first(item_heap, update, map);
    }
    sxml_map_lookup lookup;
    sxml_status status = sxml_map_find(update->map, update->key, &lookup);
    size_t entry_count = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_map_get_size(update->map, &entry_count);
    }
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const size_t result_count = lookup.is_found ? entry_count : entry_count + 1;
    if (result_count <= SXML_MAP_SMALL_ENTRY_COUNT) {
        return sxml_small_map_put_first(
            item_heap,
            &(sxml_small_map_change){
                .update = update, .lookup = lookup, .is_removal = false},
            map);
    }
    sxml_item persistent_map = {.representation = 0};
    status =
        sxml_persistent_map_make_from(item_heap, update->map, &persistent_map);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_map_update persistent_update = *update;
    persistent_update.map = persistent_map;
    status = sxml_persistent_map_put_first(item_heap, &persistent_update, map);
    sxml_item_release(persistent_map);
    return status;
}
