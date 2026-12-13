/*
 * Handwritten report kernels for parsed, untyped XMark XML.
 * Keep node numbers and borrowed attribute bytes until making the final
 * XDM string. The controls use the same tree and output construction.
 */
#include "arena_join.h"

#include "hash_internal.h"
#include "sxml/name.h"
#include "sxml/tree.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    sxml_byte_view key;
    size_t count;
    size_t last_row;
    uint32_t *members;
    size_t member_capacity;
} key_count;

typedef struct {
    key_count *slots;
    size_t capacity;
    size_t used;
} counts;

struct arena_join {
    bench *host;
    sxml_node_reference root;
    sxml_name_identifier site;
    sxml_name_identifier auctions;
    sxml_name_identifier auction;
    sxml_name_identifier buyer;
    sxml_name_identifier people;
    sxml_name_identifier person;
    sxml_name_identifier id_attribute;
    sxml_name_identifier buyer_attribute;
    sxml_name_identifier regions;
    sxml_name_identifier item;
    sxml_name_identifier location;
    sxml_name_identifier price;
    sxml_name_identifier itemref;
    counts cached;
    sxml_byte_view *person_ids;
    size_t person_count;
    bool has_projection;
};

typedef struct {
    sxml_node_reference node;
    bool has_next;
} children;

_Noreturn static void fail(const char *description) {
    (void)fprintf(stderr, "Arena report: %s\n", description);
    exit(EXIT_FAILURE);
}

static void check_status(sxml_status status, const char *description) {
    if (status != SXML_STATUS_OK) {
        fail(description);
    }
}

/* byte_count bytes (at least one) from the default allocator. */
static void *allocate(size_t byte_count) {
    return sxml_bench_allocate(sxml_default_allocator(), byte_count == 0 ? 1 : byte_count);
}

static void *allocate_zeroed(size_t count, size_t element_size) {
    if (element_size != 0 && count > SIZE_MAX / element_size) {
        fail("allocation too large");
    }
    void *memory = allocate(count * element_size);
    memset(memory, 0, count * element_size);
    return memory;
}

static void release(void *memory) { sxml_allocator_release(sxml_default_allocator(), memory); }

/* A block that grows: its memory (NULL when empty), the bytes it holds,
   and the bytes it must hold. */
typedef struct block_growth {
    void *memory;
    size_t used_byte_count;
    size_t new_byte_count;
} block_growth;

/* Moves growth's bytes into a new block of new_byte_count bytes and
   releases the old block. */
static void *grow(block_growth growth) {
    void *grown = allocate(growth.new_byte_count);
    if (growth.used_byte_count != 0) {
        memcpy(grown, growth.memory, growth.used_byte_count);
    }
    release(growth.memory);
    return grown;
}

static sxml_node_description describe(sxml_node_reference node) {
    sxml_node_description description;
    check_status(sxml_node_describe(node, &description), "cannot describe node");
    return description;
}

static children children_of(sxml_node_reference parent) {
    const sxml_node_description info = describe(parent);
    parent.node_index = info.first_child;
    return (children){.node = parent, .has_next = info.has_children};
}

static bool next_element(children *cursor, sxml_node_reference *node,
                         sxml_name_identifier *name) {
    while (cursor->has_next) {
        const sxml_node_reference current = cursor->node;
        const sxml_node_description info = describe(current);
        cursor->node.node_index = info.next_sibling;
        cursor->has_next = info.has_next_sibling;
        if (info.node_kind == SXML_NODE_KIND_ELEMENT) {
            *node = current;
            *name = info.node_name;
            return true;
        }
    }
    return false;
}

static bool next_named(children *cursor, sxml_name_identifier name, sxml_node_reference *node) {
    sxml_name_identifier actual;
    while (next_element(cursor, node, &actual)) {
        if (actual.index == name.index) {
            return true;
        }
    }
    return false;
}

static sxml_byte_view attribute(sxml_node_reference element, sxml_name_identifier name) {
    const uint32_t count = describe(element).attribute_count;
    for (uint32_t index = 0; index < count; ++index) {
        ++element.node_index.index;
        if (describe(element).node_name.index == name.index) {
            sxml_byte_view value;
            check_status(sxml_node_get_content(element, &value), "cannot read attribute");
            /* A NULL view denotes absence. An empty attribute still matches
               another empty attribute under XQuery general equality. */
            if (value.byte_count == 0) {
                value = SXML_BYTE_VIEW_FROM_LITERAL("");
            }
            return value;
        }
    }
    return (sxml_byte_view){0};
}

static key_count *find_slot(counts table, sxml_byte_view key) {
    const size_t mask = table.capacity - 1;
    size_t slot = sxml_hash_table_bytes(0, key) & mask;
    while (table.slots[slot].key.bytes != NULL &&
           !sxml_byte_view_equals(table.slots[slot].key, key)) {
        slot = (slot + 1) & mask;
    }
    return &table.slots[slot];
}

static void grow_counts(counts *table) {
    const size_t capacity = table->capacity == 0 ? 32 : table->capacity * 2;
    if (capacity <= table->capacity) {
        fail("too many keys");
    }
    counts grown = {.slots = allocate_zeroed(capacity, sizeof(*grown.slots)),
                    .capacity = capacity,
                    .used = table->used};
    for (size_t index = 0; index < table->capacity; ++index) {
        const key_count buyer = table->slots[index];
        if (buyer.key.bytes != NULL) {
            *find_slot(grown, buyer.key) = buyer;
        }
    }
    release(table->slots);
    *table = grown;
}

static key_count *count_for(counts *table, sxml_byte_view key) {
    key_count *entry = find_slot(*table, key);
    if (entry->key.bytes == NULL) {
        if (table->used >= table->capacity / 2) {
            grow_counts(table);
            entry = find_slot(*table, key);
        }
        entry->key = key;
        ++table->used;
    }
    return entry;
}

static counts count_buyers(const arena_join *join) {
    counts table = {0};
    grow_counts(&table);
    size_t ordinal = 0;
    children sites = children_of(join->root);
    sxml_node_reference site, section, auction, buyer;
    while (next_named(&sites, join->site, &site)) {
        children sections = children_of(site);
        while (next_named(&sections, join->auctions, &section)) {
            children auctions = children_of(section);
            while (next_named(&auctions, join->auction, &auction)) {
                ++ordinal;
                children buyers = children_of(auction);
                while (next_named(&buyers, join->buyer, &buyer)) {
                    const sxml_byte_view key = attribute(buyer, join->buyer_attribute);
                    if (key.bytes == NULL) {
                        continue;
                    }
                    key_count *entry = count_for(&table, key);
                    /* General equality selects an auction at most once per person. */
                    if (entry->last_row != ordinal) {
                        ++entry->count;
                        entry->last_row = ordinal;
                    }
                }
            }
        }
    }
    return table;
}

typedef struct {
    uint8_t *bytes;
    size_t length;
    size_t capacity;
} report;

static void append(report *output, sxml_byte_view bytes) {
    if (bytes.byte_count == 0) {
        return;
    }
    if (bytes.byte_count > SIZE_MAX - output->length) {
        fail("report too large");
    }
    const size_t required = output->length + bytes.byte_count;
    if (required > output->capacity) {
        size_t capacity = output->capacity == 0 ? 1024 : output->capacity;
        while (capacity < required) {
            if (capacity > SIZE_MAX / 2) {
                fail("report too large");
            }
            capacity *= 2;
        }
        output->bytes = grow((block_growth){.memory = output->bytes,
                                            .used_byte_count = output->length,
                                            .new_byte_count = capacity});
        output->capacity = capacity;
    }
    memcpy(output->bytes + output->length, bytes.bytes, bytes.byte_count);
    output->length = required;
}

static void append_count(report *output, size_t count) {
    uint8_t digits[3 * sizeof(size_t)];
    size_t offset = sizeof(digits);
    do {
        digits[--offset] = (uint8_t)('0' + count % 10);
        count /= 10;
    } while (count != 0);
    append(output, (sxml_byte_view){.bytes = digits + offset,
                                    .byte_count = sizeof(digits) - offset});
}

static sxml_name_identifier name(sxml_name_pool *pool, sxml_byte_view text) {
    sxml_name_identifier identifier;
    check_status(
        sxml_name_pool_intern_name(pool, &(sxml_name_request){.local_name = text}, &identifier),
        "cannot intern name");
    return identifier;
}

arena_join *sxml_arena_join_create(bench *run, sxml_sequence document) {
    arena_join *join = allocate(sizeof(*join));
    sxml_name_pool *pool = run->names;
    *join = (arena_join){
        .host = run,
        .site = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("site")),
        .auctions = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("closed_auctions")),
        .auction = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("closed_auction")),
        .buyer = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("buyer")),
        .people = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("people")),
        .person = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("person")),
        .id_attribute = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("id")),
        .buyer_attribute = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("person")),
        .regions = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("regions")),
        .item = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("item")),
        .location = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("location")),
        .price = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("price")),
        .itemref = name(pool, SXML_BYTE_VIEW_FROM_LITERAL("itemref")),
    };
    check_status(sxml_item_get_node(document.content, &join->root), "expected one XML document");
    return join;
}

void sxml_arena_join_destroy(arena_join *join) {
    if (join != NULL) {
        release(join->cached.slots);
        release(join->person_ids);
        release(join);
    }
}

static void project_id(arena_join *join, size_t *capacity, sxml_byte_view person_id) {
    if (join->person_count == *capacity) {
        if (*capacity > SIZE_MAX / 2 / sizeof(*join->person_ids)) {
            fail("too many people");
        }
        *capacity = *capacity == 0 ? 32 : *capacity * 2;
        join->person_ids =
            grow((block_growth){.memory = join->person_ids,
                                .used_byte_count = join->person_count * sizeof(*join->person_ids),
                                .new_byte_count = *capacity * sizeof(*join->person_ids)});
    }
    join->person_ids[join->person_count++] = person_id;
}

static void append_person(report *output, counts table, sxml_byte_view person_id) {
    if (output->length != 0) {
        append(output, SXML_BYTE_VIEW_FROM_LITERAL("\n"));
    }
    append(output, person_id);
    append(output, SXML_BYTE_VIEW_FROM_LITERAL("|"));
    append_count(output, person_id.bytes == NULL ? 0 : find_slot(table, person_id)->count);
}

/* A requested field can be an attribute of a named child, or the
   child's flat text. The benchmark fixture has at most one such child.
   Reject unfamiliar shapes instead of quietly timing a different query. */
static sxml_byte_view project_field(sxml_node_reference row, sxml_name_identifier field,
                                    sxml_name_identifier attribute_name) {
    children fields = children_of(row);
    sxml_node_reference child;
    if (!next_named(&fields, field, &child)) {
        return (sxml_byte_view){0};
    }
    sxml_node_reference extra;
    if (next_named(&fields, field, &extra)) {
        fail("expected a singleton field");
    }
    if (attribute_name.index != 0) {
        return attribute(child, attribute_name);
    }
    children text = children_of(child);
    if (!text.has_next) {
        return SXML_BYTE_VIEW_FROM_LITERAL("");
    }
    const sxml_node_description description = describe(text.node);
    if (description.node_kind != SXML_NODE_KIND_TEXT || description.has_next_sibling) {
        fail("expected flat field text");
    }
    sxml_byte_view value;
    check_status(sxml_node_get_content(text.node, &value), "cannot read field text");
    return value;
}

static sxml_sequence finish_report(arena_join *join, report *output) {
    const sxml_sequence value = sxml_bench_string(
        join->host, (sxml_byte_view){.bytes = output->bytes, .byte_count = output->length});
    release(output->bytes);
    return value;
}

static void record_group_member(key_count *entry, sxml_node_reference item) {
    if (entry->count == entry->member_capacity) {
        if (entry->member_capacity > SIZE_MAX / 2 / sizeof(*entry->members)) {
            fail("too many group members");
        }
        entry->member_capacity = entry->member_capacity == 0 ? 8 : entry->member_capacity * 2;
        entry->members = grow(
            (block_growth){.memory = entry->members,
                           .used_byte_count = entry->count * sizeof(*entry->members),
                           .new_byte_count = entry->member_capacity * sizeof(*entry->members)});
    }
    entry->members[entry->count] = item.node_index.index;
}

static int compare_groups(const void *left, const void *right) {
    const sxml_byte_view first = (*(const key_count *const *)left)->key;
    const sxml_byte_view second = (*(const key_count *const *)right)->key;
    const size_t common = first.byte_count < second.byte_count ? first.byte_count : second.byte_count;
    const int compare = common == 0 ? 0 : memcmp(first.bytes, second.bytes, common);
    if (compare != 0) {
        return compare;
    }
    return (first.byte_count > second.byte_count) - (first.byte_count < second.byte_count);
}

/* The item count of each location, ordered by location; mode
   SXML_ARENA_GROUP_ITEMS also records each group's items. */
static sxml_sequence group_report(arena_join *join, arena_join_mode mode) {
    const bool keeps_members = mode == SXML_ARENA_GROUP_ITEMS;
    counts table = {0};
    grow_counts(&table);
    children sites = children_of(join->root);
    sxml_node_reference site, regions_node, region, item;
    while (next_named(&sites, join->site, &site)) {
        children sections = children_of(site);
        while (next_named(&sections, join->regions, &regions_node)) {
            children regions = children_of(regions_node);
            sxml_name_identifier unused;
            while (next_element(&regions, &region, &unused)) {
                children items = children_of(region);
                while (next_named(&items, join->item, &item)) {
                    sxml_byte_view key = project_field(item, join->location, (sxml_name_identifier){0});
                    if (key.bytes == NULL) {
                        key = SXML_BYTE_VIEW_FROM_LITERAL("");
                    }
                    key_count *entry = count_for(&table, key);
                    if (keeps_members) {
                        record_group_member(entry, item);
                    }
                    ++entry->count;
                }
            }
        }
    }
    if (table.used > SIZE_MAX / sizeof(key_count *)) {
        fail("too many groups");
    }
    key_count **ordered = (key_count **)allocate(table.used * sizeof(key_count *));
    size_t length = 0;
    for (size_t index = 0; index < table.capacity; ++index) {
        if (table.slots[index].key.bytes != NULL) {
            ordered[length++] = &table.slots[index];
        }
    }
    if (length > 1) {
        qsort((void *)ordered, length, sizeof(*ordered), compare_groups);
    }
    report output = {0};
    for (size_t index = 0; index < length; ++index) {
        if (index != 0) {
            append(&output, SXML_BYTE_VIEW_FROM_LITERAL("\n"));
        }
        append(&output, ordered[index]->key);
        append(&output, SXML_BYTE_VIEW_FROM_LITERAL("|"));
        append_count(&output, ordered[index]->count);
        release(ordered[index]->members);
    }
    release((void *)ordered);
    release(table.slots);
    return finish_report(join, &output);
}

/* Exact for the fixture's positive decimal lexicals. Saturating the
   integer part avoids overflow and leaves the original bytes for output. */
static bool passes_price(sxml_byte_view price) {
    if (price.bytes == NULL) {
        return false;
    }
    size_t index = 0;
    unsigned integer_part = 0;
    while (index < price.byte_count && price.bytes[index] >= '0' && price.bytes[index] <= '9') {
        if (integer_part < 100) {
            integer_part = integer_part * 10U + (unsigned)(price.bytes[index] - '0');
        }
        ++index;
    }
    if (index == 0) {
        fail("expected unsigned decimal price");
    }
    if (index < price.byte_count && price.bytes[index] == '.') {
        ++index;
        while (index < price.byte_count && price.bytes[index] >= '0' && price.bytes[index] <= '9') {
            ++index;
        }
    }
    if (index != price.byte_count) {
        fail("expected unsigned decimal price");
    }
    return integer_part >= 100;
}

/* The auctions that pass the price filter; mode SXML_ARENA_EXTRACT_EAGER
   projects every field before filtering. */
static sxml_sequence extract_report(arena_join *join, arena_join_mode mode) {
    const bool projects_eagerly = mode == SXML_ARENA_EXTRACT_EAGER;
    report output = {0};
    children sites = children_of(join->root);
    sxml_node_reference site, section, auction;
    while (next_named(&sites, join->site, &site)) {
        children sections = children_of(site);
        while (next_named(&sections, join->auctions, &section)) {
            children auctions = children_of(section);
            while (next_named(&auctions, join->auction, &auction)) {
                const sxml_byte_view price =
                    project_field(auction, join->price, (sxml_name_identifier){0});
                if (!projects_eagerly && !passes_price(price)) {
                    continue;
                }
                const sxml_byte_view item = project_field(auction, join->itemref, join->item);
                const sxml_byte_view buyer = project_field(auction, join->buyer, join->buyer_attribute);
                if (projects_eagerly && !passes_price(price)) {
                    continue;
                }
                if (output.length != 0) {
                    append(&output, SXML_BYTE_VIEW_FROM_LITERAL("\n"));
                }
                append(&output, item);
                append(&output, SXML_BYTE_VIEW_FROM_LITERAL("|"));
                append(&output, buyer);
                append(&output, SXML_BYTE_VIEW_FROM_LITERAL("|"));
                append(&output, price);
            }
        }
    }
    return finish_report(join, &output);
}

sxml_sequence sxml_arena_join_evaluate(arena_join *join, arena_join_mode mode) {
    if (mode == SXML_ARENA_GROUP_COUNTS || mode == SXML_ARENA_GROUP_ITEMS) {
        return group_report(join, mode);
    }
    if (mode == SXML_ARENA_EXTRACT_LATE || mode == SXML_ARENA_EXTRACT_EAGER) {
        return extract_report(join, mode);
    }
    const bool reuse_counts = mode != SXML_ARENA_JOIN_FRESH;
    counts table = reuse_counts ? join->cached : (counts){0};
    if (table.slots == NULL) {
        table = count_buyers(join);
        if (reuse_counts) {
            join->cached = table;
        }
    }
    report output = {0};
    if (mode == SXML_ARENA_JOIN_PROJECT && join->has_projection) {
        for (size_t index = 0; index < join->person_count; ++index) {
            append_person(&output, table, join->person_ids[index]);
        }
    } else {
        const bool projecting = mode == SXML_ARENA_JOIN_PROJECT;
        size_t projection_capacity = 0;
        children sites = children_of(join->root);
        sxml_node_reference site, section, person;
        while (next_named(&sites, join->site, &site)) {
            children sections = children_of(site);
            while (next_named(&sections, join->people, &section)) {
                children people = children_of(section);
                while (next_named(&people, join->person, &person)) {
                    const sxml_byte_view person_id = attribute(person, join->id_attribute);
                    if (projecting) {
                        project_id(join, &projection_capacity, person_id);
                    }
                    append_person(&output, table, person_id);
                }
            }
        }
        join->has_projection |= projecting;
    }
    if (!reuse_counts) {
        release(table.slots);
    }
    return finish_report(join, &output);
}
