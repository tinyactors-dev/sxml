/*
 * Native OSM example. The host routes integer keys to snapshot ranges and
 * binds the selected values to XPath. The library owns neither the file
 * layout nor the host's I/O.
 */
#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#endif

#include "sxml/storage.h"
#include "sxml/xpath.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { NODE_PAGE_ROWS = 128, DIRECTORY_BLOCK_PAGES = 128, RANGE_WIDTH = 16, NODE_WIDTH = 16 };

typedef struct opened_file {
    FILE *stream;
    const char *path;
    uint64_t size;
    uint64_t copied;
    uint64_t reads;
    sxml_storage_reader *reader;
} opened_file;

typedef struct opened_projection {
    opened_file nodes, pages, blocks;
    sxml_byte_view block_index;
    bool ordered_keys;
    uint64_t page_number;
    uint64_t block_number;
    sxml_byte_view page;
    sxml_byte_view block;
} opened_projection;

typedef struct integers {
    int64_t *values;
    size_t count, capacity;
} integers;

typedef struct selected_nodes {
    integers ids;
    integers latitudes;
    integers longitudes;
} selected_nodes;

static void fail(const char *error) {
    fprintf(stderr, "%s\n", error);
    exit(EXIT_FAILURE);
}

static void check(sxml_status status) {
    if (status != SXML_STATUS_OK) {
        const sxml_byte_view name = sxml_status_name(status);
        fprintf(stderr, "SXML: %.*s\n", (int)name.byte_count, (const char *)name.bytes);
        exit(EXIT_FAILURE);
    }
}

#if defined(_WIN32)
#define seek_file _fseeki64
#define tell_file _ftelli64
#else
#define seek_file fseeko
#define tell_file ftello
#endif

/* Public positioned-source callback. Only this application touches files. */
static sxml_status read_position(void *state, sxml_storage_read_request request,
                                 sxml_storage_read_reply *reply) {
    opened_file *file = state;
    const uint64_t offset = request.offset;
    const sxml_memory_view destination = request.destination;
    if (offset > INT64_MAX || seek_file(file->stream, (int64_t)offset, SEEK_SET) != 0) {
        return SXML_STATUS_INPUT_OUTPUT_FAILED;
    }
    const size_t count = fread(destination.bytes, 1, destination.byte_count, file->stream);
    if (ferror(file->stream)) return SXML_STATUS_INPUT_OUTPUT_FAILED;
    file->copied += count;
    ++file->reads;
    *reply = (sxml_storage_read_reply){.byte_count = count};
    return SXML_STATUS_OK;
}

static void open_file(opened_file *file, const char *path, size_t maximum_bytes) {
    *file = (opened_file){.path = path};
    file->stream = fopen(path, "rb");
    if (!file->stream || setvbuf(file->stream, NULL, _IONBF, 0) != 0 ||
        seek_file(file->stream, 0, SEEK_END) != 0) fail(path);
    const int64_t size = tell_file(file->stream);
    if (size < 0) fail("Could not determine section size");
    file->size = (uint64_t)size;
    static const sxml_storage_source_operations operations = {.read = read_position};
    check(sxml_storage_reader_create(sxml_default_allocator(),
        &(sxml_storage_reader_configuration){
            .source = {.state = file, .operations = &operations, .generation = 1,
                       .byte_count = file->size},
            .maximum_bytes = maximum_bytes},
        &file->reader));
}

static sxml_byte_view read_range(opened_file *file, sxml_storage_range range) {
    sxml_storage_reader_clear(file->reader);
    check(sxml_storage_reader_begin(file->reader, range));
    sxml_storage_read_result result;
    check(sxml_storage_reader_poll(file->reader, &result));
    if (!result.is_ready) fail("Local read did not complete");
    return result.bytes;
}

static void close_file(opened_file *file) {
    if (getenv("SXML_PROJECTION_METRICS") != NULL) {
        fprintf(stderr, "%s\t%" PRIu64 "\t%" PRIu64 "\n", file->path, file->copied, file->reads);
    }
    sxml_storage_reader_destroy(file->reader);
    if (fclose(file->stream) != 0) fail("Could not close section");
}

static uint64_t unsigned_integer(const uint8_t *bytes, size_t width) {
    uint64_t value = 0;
    for (size_t byte = 0; byte < width; ++byte) value |= (uint64_t)bytes[byte] << (8 * byte);
    return value;
}

static int64_t signed_integer(const uint8_t *bytes, size_t width) {
    const uint64_t value = unsigned_integer(bytes, width);
    if (width == 4) {
        return value <= INT32_MAX ? (int64_t)value : -1 - (int64_t)(UINT32_MAX - value);
    }
    return value <= INT64_MAX ? (int64_t)value : -1 - (int64_t)(UINT64_MAX - value);
}

static void open_projection(opened_projection *store) {
    open_file(&store->nodes, "nodes.bin", NODE_PAGE_ROWS * NODE_WIDTH);
    open_file(&store->pages, "node-pages.bin", DIRECTORY_BLOCK_PAGES * RANGE_WIDTH);
    open_file(&store->blocks, "node-blocks.bin", 16 * 1024 * 1024);
    if (store->blocks.size < 16 || store->blocks.size > SIZE_MAX || store->blocks.size % RANGE_WIDTH != 0 ||
        store->nodes.size % NODE_WIDTH != 0 || store->pages.size % RANGE_WIDTH != 0) {
        fail("Invalid integer projection size");
    }
    const uint64_t rows = store->nodes.size / NODE_WIDTH;
    const uint64_t pages = (rows + NODE_PAGE_ROWS - 1) / NODE_PAGE_ROWS;
    const uint64_t blocks = (pages + DIRECTORY_BLOCK_PAGES - 1) / DIRECTORY_BLOCK_PAGES;
    if (store->pages.size / RANGE_WIDTH != pages || store->blocks.size / RANGE_WIDTH - 1 != blocks) {
        fail("Integer page files do not match their directory");
    }
    sxml_byte_view header = read_range(&store->blocks, (sxml_storage_range){0, (size_t)store->blocks.size});
    if (memcmp(header.bytes, "OSMPROJ1", 8) != 0 || unsigned_integer(header.bytes + 8, 8) > 1) {
        fail("Invalid OSM projection header");
    }
    store->block_index = (sxml_byte_view){.bytes = header.bytes + 16, .byte_count = header.byte_count - 16};
    store->ordered_keys = unsigned_integer(header.bytes + 8, 8) == 1;
    store->page_number = UINT64_MAX;
    store->block_number = UINT64_MAX;
}

static void append(integers *destination, int64_t value) {
    if (destination->count == destination->capacity) {
        if (destination->capacity > SIZE_MAX / 2 / sizeof *destination->values) fail("Too many values");
        const size_t capacity = destination->capacity ? destination->capacity * 2 : 256;
        int64_t *values = realloc(destination->values, capacity * sizeof *values);
        if (!values) fail("Could not allocate integer vector");
        destination->values = values;
        destination->capacity = capacity;
    }
    destination->values[destination->count++] = value;
}

typedef struct candidates { size_t first, past; } candidates;

static candidates select_ranges(sxml_byte_view ranges, int64_t key, bool ordered) {
    const size_t count = ranges.byte_count / RANGE_WIDTH;
    if (!ordered) return (candidates){0, count};
    size_t first = 0, past = count;
    while (first < past) {
        const size_t middle = first + (past - first) / 2;
        if (signed_integer(ranges.bytes + middle * RANGE_WIDTH, 8) <= key) first = middle + 1;
        else past = middle;
    }
    return first ? (candidates){first - 1, first} : (candidates){0, 0};
}

static bool contains(sxml_byte_view ranges, size_t index, int64_t key) {
    const uint8_t *row = ranges.bytes + index * RANGE_WIDTH;
    return signed_integer(row, 8) <= key && key <= signed_integer(row + 8, 8);
}

static sxml_storage_range short_range(uint64_t index, size_t span, uint64_t size) {
    const uint64_t offset = index * span;
    if (offset >= size) fail("Invalid projection directory position");
    const uint64_t remaining = size - offset;
    return (sxml_storage_range){offset, remaining < span ? (size_t)remaining : span};
}

static void collect_page(opened_projection *store, int64_t key, selected_nodes *result) {
    size_t first = 0;
    const size_t count = store->page.byte_count / NODE_WIDTH;
    if (store->ordered_keys) {
        size_t past = count;
        while (first < past) {
            const size_t middle = first + (past - first) / 2;
            if (signed_integer(store->page.bytes + middle * NODE_WIDTH, 8) < key) first = middle + 1;
            else past = middle;
        }
    }
    for (size_t index = first; index < count; ++index) {
        const uint8_t *record = store->page.bytes + index * NODE_WIDTH;
        if (signed_integer(record, 8) == key) {
            append(&result->ids, key);
            append(&result->latitudes, signed_integer(record + 8, 4));
            append(&result->longitudes, signed_integer(record + 12, 4));
        }
        if (store->ordered_keys) break;
    }
}

static void lookup(opened_projection *store, int64_t key, selected_nodes *result) {
    const candidates blocks = select_ranges(store->block_index, key, store->ordered_keys);
    for (size_t block = blocks.first; block < blocks.past; ++block) {
        if (!contains(store->block_index, block, key)) continue;
        if (store->block_number != block) {
            store->block = read_range(&store->pages,
                short_range(block, DIRECTORY_BLOCK_PAGES * RANGE_WIDTH, store->pages.size));
            store->block_number = block;
        }
        const candidates pages = select_ranges(store->block, key, store->ordered_keys);
        for (size_t page = pages.first; page < pages.past; ++page) {
            if (!contains(store->block, page, key)) continue;
            const uint64_t page_number = (uint64_t)block * DIRECTORY_BLOCK_PAGES + page;
            if (store->page_number != page_number) {
                store->page = read_range(&store->nodes,
                    short_range(page_number, NODE_PAGE_ROWS * NODE_WIDTH, store->nodes.size));
                store->page_number = page_number;
            }
            collect_page(store, key, result);
        }
    }
}

static int compare_keys(const void *left, const void *right) {
    const int64_t first = *(const int64_t *)left;
    const int64_t second = *(const int64_t *)right;
    return (first > second) - (first < second);
}

static size_t read_references(integers *requested) {
    enum { WAY_LIMIT = 32, REFERENCE_WINDOW_BYTES = 8192 };
    opened_file primary, refs;
    open_file(&primary, "primary.bin", WAY_LIMIT * RANGE_WIDTH);
    open_file(&refs, "refs.bin", REFERENCE_WINDOW_BYTES);
    if (primary.size % RANGE_WIDTH != 0 || refs.size % 8 != 0) fail("Invalid way projection size");
    const size_t ways = primary.size / RANGE_WIDTH < WAY_LIMIT ? (size_t)(primary.size / RANGE_WIDTH) : WAY_LIMIT;
    const sxml_byte_view selected = read_range(&primary, (sxml_storage_range){0, ways * RANGE_WIDTH});
    for (size_t index = 0; index < ways; ++index) {
        const uint8_t *way = selected.bytes + index * RANGE_WIDTH;
        uint64_t first = unsigned_integer(way, 8);
        uint64_t count = unsigned_integer(way + 8, 4);
        if (first > refs.size / 8 || count > refs.size / 8 - first) fail("Invalid way reference range");
        while (count != 0) {
            const size_t batch = count < REFERENCE_WINDOW_BYTES / 8 ? (size_t)count : REFERENCE_WINDOW_BYTES / 8;
            const sxml_byte_view values = read_range(&refs, (sxml_storage_range){first * 8, batch * 8});
            for (size_t offset = 0; offset < values.byte_count; offset += 8) {
                append(requested, signed_integer(values.bytes + offset, 8));
            }
            first += batch;
            count -= batch;
        }
    }
    close_file(&refs);
    close_file(&primary);
    return ways;
}

typedef struct query_column {
    sxml_byte_view name;
    integers column;
} query_column;

static sxml_sequence make_column(sxml_item_heap *heap, integers column) {
    if (!column.count) return sxml_sequence_empty();
    if (column.count > SIZE_MAX / sizeof(sxml_item)) fail("Too many query items");
    sxml_item *items = malloc(column.count * sizeof *items);
    if (!items) fail("Could not allocate query column");
    for (size_t index = 0; index < column.count; ++index) {
        items[index] = sxml_atomic_item_from_integer(column.values[index]);
    }
    sxml_sequence result;
    const sxml_status status = sxml_sequence_make_vector(heap,
        (sxml_item_view){.items = items, .item_count = column.count}, &result);
    for (size_t index = 0; index < column.count; ++index) sxml_item_release(items[index]);
    free(items);
    check(status);
    return result;
}

static void evaluate(sxml_byte_view expression, const query_column *columns, size_t count) {
    const sxml_allocator allocator = sxml_default_allocator();
    sxml_processor *processor = NULL;
    check(sxml_processor_create(allocator, &(sxml_processor_configuration){.allocator = allocator}, &processor));
    sxml_variable_binding variables[4] = {0};
    sxml_variable_declaration declarations[4] = {0};
    for (size_t index = 0; index < count; ++index) {
        check(sxml_name_pool_intern_name(sxml_processor_get_name_pool(processor),
            &(sxml_name_request){.local_name = columns[index].name}, &variables[index].variable_name));
        declarations[index] = (sxml_variable_declaration){
            .variable_name = variables[index].variable_name,
            .declared_type = {.item_type = {.index = SXML_TYPE_XS_INTEGER}, .occurrence = SXML_OCCURRENCE_ZERO_OR_MORE}};
        variables[index].value = make_column(sxml_processor_get_item_heap(processor), columns[index].column);
    }
    sxml_xpath_expression *query = NULL;
    check(sxml_xpath_expression_create(allocator, &(sxml_xpath_expression_configuration){
        .processor = processor, .expression_text = expression, .static_context.variable_declarations = {declarations, count}}, &query));
    sxml_sequence answer;
    check(sxml_xpath_expression_evaluate(query, &(sxml_xpath_evaluation_request){
        .dynamic_context.variable_bindings = {.variable_bindings = variables, .variable_binding_count = count}}, &answer));
    sxml_item item;
    check(sxml_sequence_get_item(answer, (sxml_item_request){0}, &item));
    sxml_atomic_datum datum;
    check(sxml_atomic_item_get_datum(item, &datum));
    if (datum.datum_kind != SXML_DATUM_KIND_STRING) fail("Expected a text result");
    const sxml_byte_view bytes = datum.datum_details.string.utf8;
    if ((bytes.byte_count && fwrite(bytes.bytes, 1, bytes.byte_count, stdout) != bytes.byte_count) ||
        putchar('\n') == EOF) fail("Could not write result");
    sxml_sequence_release(answer);
    sxml_xpath_expression_destroy(query);
    for (size_t index = 0; index < count; ++index) sxml_sequence_release(variables[index].value);
    sxml_processor_destroy(processor);
}

int main(int argc, char **argv) {
    const bool joins = argc == 2 && strcmp(argv[1], "join") == 0;
    const bool looks_up = argc == 3 && strcmp(argv[1], "lookup") == 0;
    if (!joins && !looks_up) fail("Usage: sxml-osm-query join | lookup ID (run in the projection directory)");
    opened_projection store;
    open_projection(&store);
    selected_nodes result = {0};
    if (joins) {
        integers requested = {0};
        const size_t ways = read_references(&requested);
        if (requested.count) qsort(requested.values, requested.count, sizeof requested.values[0], compare_keys);
        size_t distinct = 0;
        for (size_t index = 0; index < requested.count; ++index) {
            if (index && requested.values[index] == requested.values[index - 1]) continue;
            ++distinct;
            lookup(&store, requested.values[index], &result);
        }
        free(requested.values);
        int64_t counts[] = {(int64_t)ways, (int64_t)distinct};
        const query_column columns[] = {
            {SXML_BYTE_VIEW_INITIALIZER("counts"), {counts, 2, 2}},
            {SXML_BYTE_VIEW_INITIALIZER("lat"), result.latitudes},
            {SXML_BYTE_VIEW_INITIALIZER("lon"), result.longitudes},
        };
        evaluate(SXML_BYTE_VIEW_FROM_LITERAL(
            "string-join(('ways=' || $counts[1], 'distinct-refs=' || $counts[2], 'resolved=' || count($lat), "
            "'latitude-total=' || sum($lat) div 10000000, 'longitude-total=' || sum($lon) div 10000000), "
            "codepoints-to-string(10))"), columns, sizeof columns / sizeof columns[0]);
    } else {
        char *end = NULL;
        errno = 0;
        const int64_t key = strtoimax(argv[2], &end, 10);
        if (errno || end == argv[2] || *end) fail("Invalid lookup key");
        lookup(&store, key, &result);
        const query_column columns[] = {
            {SXML_BYTE_VIEW_INITIALIZER("id"), result.ids},
            {SXML_BYTE_VIEW_INITIALIZER("lat"), result.latitudes},
            {SXML_BYTE_VIEW_INITIALIZER("lon"), result.longitudes},
        };
        evaluate(SXML_BYTE_VIEW_FROM_LITERAL(
            "string-join(for $i in 1 to count($id) return $id[$i] || '|' || $lat[$i] || '|' || $lon[$i], "
            "codepoints-to-string(10))"), columns, sizeof columns / sizeof columns[0]);
    }
    free(result.ids.values);
    free(result.latitudes.values);
    free(result.longitudes.values);
    close_file(&store.blocks);
    close_file(&store.pages);
    close_file(&store.nodes);
    return EXIT_SUCCESS;
}
