/*
 * The indexed-pages example's OSM projection. The XML reader and parser
 * send events straight to this application. The layout belongs to the
 * example and is read by projection.xq and the native query runner.
 */
#include "sxml/processor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { NODE_PAGE_ROWS = 128, DIRECTORY_BLOCK_PAGES = 128 };

typedef enum element_kind { OTHER, NODE, WAY, RELATION, REFERENCE, TAG } element_kind;

typedef struct integer_range {
    int64_t minimum;
    int64_t maximum;
} integer_range;

typedef struct tag_text {
    uint8_t *bytes;
    size_t byte_count;
    size_t capacity;
    bool present;
} tag_text;

typedef struct projection {
    FILE *nodes;
    FILE *pages;
    FILE *blocks;
    FILE *ways;
    FILE *references;
    FILE *tags;
    FILE *relations;
    FILE *primary;
    sxml_name_identifier osm, node, way, relation, nd, tag, id, lat, lon, ref, k, v;
    unsigned depth;
    element_kind record;
    element_kind child;
    int64_t key, latitude, longitude, reference, previous_key;
    uint64_t node_count, page_count, reference_count, way_reference_start;
    integer_range page_range;
    integer_range block_range;
    bool has_key, has_latitude, has_longitude, has_reference, is_primary, keys_are_increasing;
    tag_text tag_key;
    tag_text tag_value;
} projection;

static void fail(const char *error) {
    fprintf(stderr, "%s\n", error);
    exit(EXIT_FAILURE);
}

static FILE *open_output(const char *name) {
    FILE *file = fopen(name, "wbx");
    if (file == NULL || setvbuf(file, NULL, _IOFBF, 64 * 1024) != 0) fail(name);
    return file;
}

static void write_bytes(FILE *file, const void *bytes, size_t byte_count) {
    if (byte_count && fwrite(bytes, 1, byte_count, file) != byte_count) fail("Write failed");
}

static void encode_integer(uint8_t *bytes, uint64_t value, size_t width) {
    for (size_t byte = 0; byte < width; ++byte) bytes[byte] = (uint8_t)(value >> (byte * 8));
}

static void write_integer(FILE *file, uint64_t value, size_t width) {
    uint8_t bytes[8];
    encode_integer(bytes, value, width);
    write_bytes(file, bytes, width);
}

static void write_range(FILE *file, integer_range range) {
    uint8_t bytes[16];
    encode_integer(bytes, (uint64_t)range.minimum, 8);
    encode_integer(bytes + 8, (uint64_t)range.maximum, 8);
    write_bytes(file, bytes, sizeof bytes);
}

static int64_t parse_number(sxml_byte_view text, size_t scale) {
    const bool negative = text.byte_count && text.bytes[0] == '-';
    const bool signed_value = negative || (text.byte_count && text.bytes[0] == '+');
    uint64_t number = 0;
    const uint64_t maximum = (uint64_t)INT64_MAX + (uint64_t)negative;
    size_t fraction = 0;
    bool has_dot = false;
    bool has_digit = false;
    for (size_t index = signed_value; index < text.byte_count; ++index) {
        const uint8_t byte = text.bytes[index];
        if (byte == '.' && scale && !has_dot) {
            has_dot = true;
            continue;
        }
        if (byte < '0' || byte > '9' || (has_dot && ++fraction > scale)) fail("Invalid integer or coordinate");
        const uint64_t digit = byte - '0';
        if (number > (maximum - digit) / 10) fail("Number overflow");
        number = number * 10 + digit;
        has_digit = true;
    }
    if (!has_digit) fail("Missing numeric value");
    for (; fraction < scale; ++fraction) {
        if (number > maximum / 10) fail("Coordinate overflow");
        number *= 10;
    }
    if (number == UINT64_C(9223372036854775808)) return INT64_MIN;
    return negative ? -(int64_t)number : (int64_t)number;
}

static void copy_tag(tag_text *target, sxml_byte_view text) {
    if (text.byte_count > UINT32_MAX) fail("Way tag is too large");
    if (text.byte_count > target->capacity) {
        uint8_t *bytes = realloc(target->bytes, text.byte_count);
        if (!bytes) fail("Could not allocate way tag");
        target->bytes = bytes;
        target->capacity = text.byte_count;
    }
    if (text.byte_count) memcpy(target->bytes, text.bytes, text.byte_count);
    target->byte_count = text.byte_count;
    target->present = true;
}

static bool tag_equals(const tag_text *text, sxml_byte_view expected) {
    return text->byte_count == expected.byte_count &&
           memcmp(text->bytes, expected.bytes, expected.byte_count) == 0;
}

static sxml_status document(void *state, const sxml_document_start_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status no_event(void *state) {
    (void)state;
    return SXML_STATUS_OK;
}

static sxml_status namespace_event(void *state, const sxml_namespace_binding *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status text_event(void *state, const sxml_text_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status comment(void *state, const sxml_comment_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status instruction(void *state, const sxml_processing_instruction_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status entity(void *state, const sxml_unparsed_entity *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status start(void *state, const sxml_element_start_event *event) {
    projection *sink = state;
    const uint32_t name = event->element_name.index;
    ++sink->depth;
    if (sink->depth == 1 && name != sink->osm.index) fail("Expected an OSM document");
    if (sink->depth == 2) {
        sink->record = name == sink->node.index ? NODE : name == sink->way.index ? WAY :
                       name == sink->relation.index ? RELATION : OTHER;
        sink->has_key = sink->has_latitude = sink->has_longitude = sink->is_primary = false;
        sink->way_reference_start = sink->reference_count;
    }
    if (sink->depth == 3 && sink->record == WAY) {
        sink->child = name == sink->nd.index ? REFERENCE : name == sink->tag.index ? TAG : OTHER;
        sink->has_reference = sink->tag_key.present = sink->tag_value.present = false;
    }
    return SXML_STATUS_OK;
}

static sxml_status attribute(void *state, const sxml_attribute_event *event) {
    projection *sink = state;
    const uint32_t name = event->attribute_name.index;
    if (sink->depth == 2 && sink->record != OTHER) {
        if (name == sink->id.index) {
            sink->key = parse_number(event->attribute_value, 0);
            sink->has_key = true;
        } else if (sink->record == NODE && name == sink->lat.index) {
            sink->latitude = parse_number(event->attribute_value, 7);
            sink->has_latitude = true;
        } else if (sink->record == NODE && name == sink->lon.index) {
            sink->longitude = parse_number(event->attribute_value, 7);
            sink->has_longitude = true;
        }
    }
    if (sink->depth == 3 && sink->record == WAY) {
        if (sink->child == REFERENCE && name == sink->ref.index) {
            sink->reference = parse_number(event->attribute_value, 0);
            sink->has_reference = true;
        } else if (sink->child == TAG && name == sink->k.index) {
            copy_tag(&sink->tag_key, event->attribute_value);
        } else if (sink->child == TAG && name == sink->v.index) {
            copy_tag(&sink->tag_value, event->attribute_value);
        }
    }
    return SXML_STATUS_OK;
}

static void write_tag(projection *sink) {
    if (!sink->has_key || !sink->tag_key.present || !sink->tag_value.present) fail("Incomplete way tag");
    uint8_t header[16];
    encode_integer(header, (uint64_t)sink->key, 8);
    encode_integer(header + 8, sink->tag_key.byte_count, 4);
    encode_integer(header + 12, sink->tag_value.byte_count, 4);
    write_bytes(sink->tags, header, sizeof header);
    write_bytes(sink->tags, sink->tag_key.bytes, sink->tag_key.byte_count);
    write_bytes(sink->tags, sink->tag_value.bytes, sink->tag_value.byte_count);
    if (tag_equals(&sink->tag_key, SXML_BYTE_VIEW_FROM_LITERAL("highway")) &&
        tag_equals(&sink->tag_value, SXML_BYTE_VIEW_FROM_LITERAL("primary"))) sink->is_primary = true;
}

static void finish_page(projection *sink) {
    write_range(sink->pages, sink->page_range);
    if (sink->page_count % DIRECTORY_BLOCK_PAGES == 0) {
        sink->block_range = sink->page_range;
    } else {
        if (sink->page_range.minimum < sink->block_range.minimum) sink->block_range.minimum = sink->page_range.minimum;
        if (sink->page_range.maximum > sink->block_range.maximum) sink->block_range.maximum = sink->page_range.maximum;
    }
    ++sink->page_count;
    if (sink->page_count % DIRECTORY_BLOCK_PAGES == 0) write_range(sink->blocks, sink->block_range);
}

static void write_node(projection *sink) {
    if (!sink->has_latitude || !sink->has_longitude || sink->latitude < INT32_MIN ||
        sink->latitude > INT32_MAX || sink->longitude < INT32_MIN ||
        sink->longitude > INT32_MAX) fail("Invalid coordinates");
    if (sink->node_count % NODE_PAGE_ROWS == 0) {
        sink->page_range = (integer_range){.minimum = sink->key, .maximum = sink->key};
    } else {
        if (sink->key < sink->page_range.minimum) sink->page_range.minimum = sink->key;
        if (sink->key > sink->page_range.maximum) sink->page_range.maximum = sink->key;
    }
    if (sink->node_count && sink->key <= sink->previous_key) sink->keys_are_increasing = false;
    uint8_t row[16];
    encode_integer(row, (uint64_t)sink->key, 8);
    encode_integer(row + 8, (uint32_t)sink->latitude, 4);
    encode_integer(row + 12, (uint32_t)sink->longitude, 4);
    write_bytes(sink->nodes, row, sizeof row);
    sink->previous_key = sink->key;
    ++sink->node_count;
    if (sink->node_count % NODE_PAGE_ROWS == 0) finish_page(sink);
}

static void write_way(projection *sink) {
    const uint64_t count = sink->reference_count - sink->way_reference_start;
    if (count > UINT32_MAX) fail("Too many references in way");
    uint8_t row[24];
    encode_integer(row, (uint64_t)sink->key, 8);
    encode_integer(row + 8, sink->way_reference_start, 8);
    encode_integer(row + 16, count, 4);
    encode_integer(row + 20, sink->is_primary, 4);
    write_bytes(sink->ways, row, sizeof row);
    if (sink->is_primary) write_bytes(sink->primary, row + 8, 16);
}

static sxml_status end(void *state) {
    projection *sink = state;
    if (sink->depth == 3 && sink->record == WAY) {
        if (sink->child == REFERENCE) {
            if (!sink->has_reference) fail("Way reference missing ref");
            write_integer(sink->references, (uint64_t)sink->reference, 8);
            ++sink->reference_count;
        } else if (sink->child == TAG) {
            write_tag(sink);
        }
    }
    if (sink->depth == 2 && sink->record != OTHER) {
        if (!sink->has_key) fail("OSM record missing id");
        if (sink->record == NODE) write_node(sink);
        else if (sink->record == WAY) write_way(sink);
        else write_integer(sink->relations, (uint64_t)sink->key, 8);
    }
    --sink->depth;
    return SXML_STATUS_OK;
}

static sxml_status input_read(void *state, sxml_memory_view space, sxml_byte_reading *result) {
    FILE *input = state;
    const size_t count = fread(space.bytes, 1, space.byte_count, input);
    if (ferror(input)) return SXML_STATUS_INPUT_OUTPUT_FAILED;
    *result = (sxml_byte_reading){.byte_count = count, .is_end = feof(input)};
    return SXML_STATUS_OK;
}

static sxml_name_identifier intern_name(sxml_name_pool *pool, sxml_byte_view name) {
    sxml_name_identifier identifier;
    if (sxml_name_pool_intern_name(pool, &(sxml_name_request){.local_name = name}, &identifier) != SXML_STATUS_OK) {
        fail("Could not intern name");
    }
    return identifier;
}

int main(int argc, char **argv) {
    if (argc != 2) fail("Usage: sxml-osm-projection INPUT.osm (run in a new private directory)");
    FILE *input = fopen(argv[1], "rb");
    if (!input) fail("Could not open input");
    const sxml_allocator allocator = sxml_default_allocator();
    sxml_name_pool *pool = NULL;
    if (sxml_name_pool_create(allocator, &(sxml_name_pool_configuration){
        .allocator = allocator, .maximum_byte_count = 16777216}, &pool) != SXML_STATUS_OK) fail("Could not create name pool");
    sxml_xml_parser *parser = NULL;
    if (sxml_xml_parser_create(allocator, &(sxml_xml_parser_configuration){
        .allocator = allocator, .name_pool = pool,
        .limits = {.maximum_entity_expansion_byte_count = 4194304}}, &parser) != SXML_STATUS_OK) fail("Could not create parser");
#define NAME(tag) intern_name(pool, SXML_BYTE_VIEW_FROM_LITERAL(#tag))
    projection sink = {
        .nodes = open_output("nodes.bin"), .pages = open_output("node-pages.bin"),
        .blocks = open_output("node-blocks.bin"), .ways = open_output("ways.bin"),
        .references = open_output("refs.bin"), .tags = open_output("way-tags.bin"),
        .relations = open_output("relations.bin"), .primary = open_output("primary.bin"),
        .osm = NAME(osm), .node = NAME(node), .way = NAME(way), .nd = NAME(nd), .tag = NAME(tag),
        .relation = NAME(relation), .id = NAME(id), .lat = NAME(lat), .lon = NAME(lon),
        .ref = NAME(ref), .k = NAME(k), .v = NAME(v), .keys_are_increasing = true,
    };
#undef NAME
    const sxml_tree_builder_operations operations = {
        .start_document = document, .end_document = no_event, .start_element = start, .end_element = end,
        .add_namespace_binding = namespace_event, .add_attribute = attribute,
        .add_text = text_event, .add_comment = comment, .add_processing_instruction = instruction,
        .add_unparsed_entity = entity,
    };
    const sxml_byte_reader_operations readers = {.read = input_read};
    const sxml_byte_reader reader = {.state = input, .operations = &readers};
    sxml_diagnostic diagnostic = {0};
    write_bytes(sink.blocks, "OSMPROJ1", 8);
    write_integer(sink.blocks, 0, 8);
    const sxml_status status = sxml_xml_parser_parse_reader(parser,
        &(sxml_xml_reader_parse_request){
            .parse_request = &(sxml_xml_parse_request){.uses_direct_reader = true, .diagnostic = &diagnostic},
            .reader = &reader},
        (sxml_tree_builder){.state = &sink, .operations = &operations});
    sxml_xml_parser_destroy(parser);
    sxml_name_pool_destroy(pool);
    if (status != SXML_STATUS_OK) {
        fprintf(stderr, "XML status %d at line %u\n", status, diagnostic.location.line_number);
        return EXIT_FAILURE;
    }
    if (sink.node_count % NODE_PAGE_ROWS != 0) finish_page(&sink);
    if (sink.page_count % DIRECTORY_BLOCK_PAGES != 0) write_range(sink.blocks, sink.block_range);
    if (fseek(sink.blocks, 8L, SEEK_SET) != 0) fail("Could not finish directory");
    write_integer(sink.blocks, sink.keys_are_increasing, 8);
    FILE *files[] = {input, sink.nodes, sink.pages, sink.blocks, sink.ways, sink.references,
                     sink.tags, sink.relations, sink.primary};
    for (size_t index = 0; index < sizeof files / sizeof files[0]; ++index) {
        if (fclose(files[index]) != 0) fail("Close failed");
    }
    free(sink.tag_key.bytes);
    free(sink.tag_value.bytes);
    return EXIT_SUCCESS;
}
