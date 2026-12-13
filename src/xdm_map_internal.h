#pragma once

#include "sxml/memory.h"
#include "sxml/status.h"
#include "sxml/xdm.h"

/*
 * Map operations beyond include/sxml/xdm.h that the function library needs
 * (src/xdm_map.c, docs/DECISIONS.md D61, D90). Internal to sxml.
 *
 * Thread safety: as sxml_map_put.
 */

typedef enum sxml_map_key_presence {
    SXML_MAP_KEY_ABSENT,
    SXML_MAP_KEY_PRESENT,
} sxml_map_key_presence;

/* Tests for a key without reading the matching entry's value or position. */
SXML_NODISCARD sxml_status sxml_map_has_key(sxml_item map, sxml_item key,
                                            sxml_map_key_presence *presence);

/* Result of a zero-allocation UTF-8 string key probe (D339). */
typedef struct sxml_map_string_lookup {
    bool is_found;
} sxml_map_string_lookup;

/* Tests whether map contains a string-family key whose UTF-8 bytes equal
   utf8, without allocating an XDM string item (D339). */
SXML_NODISCARD sxml_status sxml_map_has_string_key(
    sxml_item map, sxml_byte_view utf8, sxml_map_string_lookup *lookup);

typedef struct sxml_integer_key_marks {
    uint64_t *words;
    size_t key_limit;
} sxml_integer_key_marks;

/* Marks inline integer keys 1 through key_limit. A map with other key
   types is ineligible. On false, the caller discards the partial marks. */
bool sxml_map_mark_integer_keys(sxml_item map, sxml_integer_key_marks marks);

enum { SXML_MAP_CURSOR_PATH_CAPACITY = 96 };
struct sxml_map_node;
struct sxml_record_cell;
struct sxml_map_block_edits;

/* A borrowed map's entries in insertion order. Do not edit or release
   the map while the cursor is in use. */
typedef struct sxml_map_entry_cursor {
    const sxml_map_entry *entries;
    struct sxml_record_cell *record;
    const struct sxml_map_block_edits *edited_block;
    size_t index;
    size_t prefix_count;
    const struct sxml_map_node *next_tree;
    const struct sxml_map_node *path[SXML_MAP_CURSOR_PATH_CAPACITY];
    size_t depth;
} sxml_map_entry_cursor;

typedef struct sxml_map_entry_step {
    bool has_entry;
    sxml_map_entry entry;
} sxml_map_entry_step;

SXML_NODISCARD sxml_status sxml_map_entry_cursor_start(sxml_item map, sxml_map_entry_cursor *cursor);
SXML_NODISCARD sxml_status sxml_map_entry_cursor_next(sxml_map_entry_cursor *cursor,
                                                     sxml_map_entry_step *step);

/* Appends a missing key, or returns an owned reference to the original map. */
SXML_NODISCARD sxml_status sxml_map_put_if_absent(sxml_item_heap *item_heap,
                                                 const sxml_map_update *update,
                                                 sxml_item *map);

/* What a put does with an entry that already has the key. */
typedef enum sxml_map_existing_entry {
    /* The new value replaces the old, at the old position. */
    SXML_MAP_EXISTING_ENTRY_REPLACED,
    SXML_MAP_EXISTING_ENTRY_KEPT,
} sxml_map_existing_entry;

typedef struct sxml_map_assembly_entry {
    sxml_item key;
    sxml_sequence value;
    sxml_map_existing_entry existing_entry;
} sxml_map_assembly_entry;

/* Updates a private assembly accumulator with borrowed key and value.
   The caller owns *map and must release it without reading it if this
   operation fails. Any map shared with a caller is preserved. */
SXML_NODISCARD sxml_status sxml_map_assembly_put(sxml_item_heap *item_heap, sxml_item *map,
                                                const sxml_map_assembly_entry *entry);

bool sxml_map_has_private_assembly(sxml_item_heap *heap, sxml_item map);

/* Makes an empty private ordered block with space for up to capacity keys. */
SXML_NODISCARD sxml_status sxml_map_make_assembly(sxml_item_heap *heap, size_t capacity,
                                                 sxml_item *map);

typedef struct sxml_map_batch_merge {
    sxml_sequence maps;
    size_t entry_capacity;
    sxml_duplicate_key_policy policy;
    sxml_error_record *error_record;
} sxml_map_batch_merge;

/* Builds a hashed entry block in input order without intermediate maps. */
SXML_NODISCARD sxml_status sxml_map_batch_merge_entries(sxml_item_heap *heap,
                                                        const sxml_map_batch_merge *request,
                                                        sxml_item *map);

typedef struct sxml_map_key_append {
    sxml_item base;
    sxml_sequence keys;
    size_t key_count;
    sxml_sequence value;
} sxml_map_key_append;

/* Adds atomic keys in order with the same value, keeping existing keys.
   The keys must be stored and their count known. */
SXML_NODISCARD sxml_status sxml_map_append_keys(sxml_item_heap *heap,
                                               const sxml_map_key_append *request,
                                               sxml_item *map);

/*
 * Makes the map with update->key set to update->value as its first entry,
 * the other entries keeping their order; an entry with an equal key is
 * dropped, and its key with it. Writes the map, owned, to *map. O(log n) on
 * a persistent map (a result of sxml_map_put, sxml_map_remove or this
 * function); an entry block or record is converted once, O(n log n), unless
 * the result has at most 8 entries. map:merge uses it to merge earlier maps
 * into a later, larger one (D90). Failures as for sxml_map_put.
 */
SXML_NODISCARD sxml_status sxml_map_put_first(sxml_item_heap *item_heap,
                                              const sxml_map_update *update,
                                              sxml_item *map);
