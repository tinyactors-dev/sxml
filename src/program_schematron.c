#include "program_internal.h"

#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "memory_internal.h"
#include "processor_internal.h"

/*
 * Precompiled ISO Schematron schema save/load (docs/BYTECODE.md).
 * Kept in its own translation unit so linking XPath, XQuery, or XSLT
 * never pulls in Schematron (D227).
 */

enum {
    SXML_PROGRAM_SCHEMATRON_MAX_ENTRIES = 1000000U,
    SXML_PROGRAM_SCHEMATRON_MAX_TEXT_BYTES = 64U * 1024U * 1024U,
};

static sxml_status read_bounded_count(sxml_binary_reader *reader, uint32_t *count) {
    uint64_t wide = 0;
    const sxml_status status = sxml_binary_read_varuint(reader, &wide);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (wide > SXML_PROGRAM_SCHEMATRON_MAX_ENTRIES) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    *count = (uint32_t)wide;
    return SXML_STATUS_OK;
}

static sxml_status read_uint32_value(sxml_binary_reader *reader, uint32_t *value) {
    uint64_t wide = 0;
    const sxml_status status = sxml_binary_read_varuint(reader, &wide);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (wide > UINT32_MAX) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    *value = (uint32_t)wide;
    return SXML_STATUS_OK;
}

static sxml_status encode_text_range(sxml_binary_writer *writer, sxml_schematron_text range) {
    sxml_status status = sxml_binary_write_varuint(writer, range.byte_offset);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, range.byte_count);
    }
    return status;
}

static sxml_status decode_text_range(sxml_binary_reader *reader, size_t text_byte_count,
                                     sxml_schematron_text *range) {
    sxml_status status = read_uint32_value(reader, &range->byte_offset);
    if (status == SXML_STATUS_OK) {
        status = read_uint32_value(reader, &range->byte_count);
    }
    if (status == SXML_STATUS_OK &&
        ((size_t)range->byte_offset > text_byte_count ||
         (size_t)range->byte_count > text_byte_count - (size_t)range->byte_offset)) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    return status;
}

static sxml_status encode_reference_list(sxml_binary_writer *writer,
                                         sxml_schematron_reference_list list) {
    sxml_status status = sxml_binary_write_varuint(writer, list.first_reference);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, list.reference_count);
    }
    return status;
}

static sxml_status decode_reference_list(sxml_binary_reader *reader, size_t reference_count,
                                         sxml_schematron_reference_list *list) {
    sxml_status status = read_uint32_value(reader, &list->first_reference);
    if (status == SXML_STATUS_OK) {
        status = read_uint32_value(reader, &list->reference_count);
    }
    if (status == SXML_STATUS_OK &&
        ((size_t)list->first_reference > reference_count ||
         (size_t)list->reference_count > reference_count - (size_t)list->first_reference)) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    return status;
}

static sxml_status encode_ast_span(sxml_binary_writer *writer, sxml_ast_source_span span) {
    sxml_status status = sxml_binary_write_varuint(writer, span.byte_offset);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, span.line_number);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, span.column_number);
    }
    return status;
}

static sxml_status decode_ast_span(sxml_binary_reader *reader, sxml_ast_source_span *span) {
    sxml_status status = read_uint32_value(reader, &span->byte_offset);
    if (status == SXML_STATUS_OK) {
        status = read_uint32_value(reader, &span->line_number);
    }
    if (status == SXML_STATUS_OK) {
        status = read_uint32_value(reader, &span->column_number);
    }
    return status;
}

static sxml_status encode_entry(sxml_binary_writer *writer, const sxml_schematron_entry *entry) {
    sxml_status status = sxml_binary_write_uint8(writer, (uint8_t)entry->entry_kind);
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, entry->dynamic_mask);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->identifier);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->role);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->flag);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->severity);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->see);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->icon);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->formal_public_identifier);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->language);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->test);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->context);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->visit_each);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, entry->pattern);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_reference_list(writer, entry->diagnostics);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_reference_list(writer, entry->properties);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, entry->document);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_ast_span(writer, entry->source_span);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_ast_span(writer, entry->subject_span);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, entry->subject_document);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(writer, entry->preserves_space ? 1U : 0U);
    }
    return status;
}

typedef struct entry_decode_bounds {
    size_t text_byte_count;
    size_t reference_count;
    size_t pattern_count;
    size_t document_count;
} entry_decode_bounds;

static sxml_status decode_entry(sxml_binary_reader *reader, const entry_decode_bounds *bounds,
                                sxml_schematron_entry *entry) {
    memset(entry, 0, sizeof(*entry));
    uint8_t kind_byte = 0;
    uint8_t preserves_byte = 0;
    sxml_status status = sxml_binary_read_uint8(reader, &kind_byte);
    if (status == SXML_STATUS_OK && kind_byte > (uint8_t)SXML_SCHEMATRON_ENTRY_RULE) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    entry->entry_kind = (sxml_schematron_entry_kind)kind_byte;
    if (status == SXML_STATUS_OK) {
        status = read_uint32_value(reader, &entry->dynamic_mask);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, bounds->text_byte_count, &entry->identifier);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, bounds->text_byte_count, &entry->role);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, bounds->text_byte_count, &entry->flag);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, bounds->text_byte_count, &entry->severity);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, bounds->text_byte_count, &entry->see);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, bounds->text_byte_count, &entry->icon);
    }
    if (status == SXML_STATUS_OK) {
        status =
            decode_text_range(reader, bounds->text_byte_count, &entry->formal_public_identifier);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, bounds->text_byte_count, &entry->language);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, bounds->text_byte_count, &entry->test);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, bounds->text_byte_count, &entry->context);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, bounds->text_byte_count, &entry->visit_each);
    }
    if (status == SXML_STATUS_OK) {
        status = read_uint32_value(reader, &entry->pattern);
    }
    if (status == SXML_STATUS_OK && bounds->pattern_count > 0 &&
        entry->pattern >= bounds->pattern_count) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK) {
        status = decode_reference_list(reader, bounds->reference_count, &entry->diagnostics);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_reference_list(reader, bounds->reference_count, &entry->properties);
    }
    if (status == SXML_STATUS_OK) {
        status = read_uint32_value(reader, &entry->document);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_ast_span(reader, &entry->source_span);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_ast_span(reader, &entry->subject_span);
    }
    if (status == SXML_STATUS_OK) {
        status = read_uint32_value(reader, &entry->subject_document);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(reader, &preserves_byte);
    }
    entry->preserves_space = preserves_byte != 0;
    if (status == SXML_STATUS_OK && bounds->document_count > 0 &&
        (entry->document >= bounds->document_count ||
         entry->subject_document >= bounds->document_count)) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    return status;
}

static sxml_status encode_annotation(sxml_binary_writer *writer,
                                     const sxml_schematron_annotation_entry *entry) {
    sxml_status status = encode_text_range(writer, entry->identifier);
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->language);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->role);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, entry->scheme);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_uint8(writer, entry->preserves_space ? 1U : 0U);
    }
    return status;
}

static sxml_status decode_annotation(sxml_binary_reader *reader, size_t text_byte_count,
                                     sxml_schematron_annotation_entry *entry) {
    memset(entry, 0, sizeof(*entry));
    uint8_t preserves_byte = 0;
    sxml_status status = decode_text_range(reader, text_byte_count, &entry->identifier);
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, text_byte_count, &entry->language);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, text_byte_count, &entry->role);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, text_byte_count, &entry->scheme);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(reader, &preserves_byte);
    }
    entry->preserves_space = preserves_byte != 0;
    return status;
}

static sxml_status encode_table(sxml_binary_writer *writer, const sxml_schematron_table *table) {
    /* Write text store first so decoding can bounds-check every text range. */
    sxml_status status = sxml_binary_write_view(
        writer,
        (sxml_byte_view){.bytes = table->text_bytes, .byte_count = table->text_byte_count});
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, table->reference_count);
    }
    for (size_t reference_index = 0;
         status == SXML_STATUS_OK && reference_index < table->reference_count;
         reference_index += 1U) {
        status = sxml_binary_write_varuint(writer, table->references[reference_index]);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, table->pattern_count);
    }
    for (size_t pattern_index = 0;
         status == SXML_STATUS_OK && pattern_index < table->pattern_count; pattern_index += 1U) {
        const sxml_schematron_pattern_entry *pattern = &table->patterns[pattern_index];
        status = encode_text_range(writer, pattern->identifier);
        if (status == SXML_STATUS_OK) {
            status = encode_text_range(writer, pattern->name);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_text_range(writer, pattern->role);
        }
        if (status == SXML_STATUS_OK) {
            status = encode_text_range(writer, pattern->documents);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_binary_write_uint8(writer, pattern->is_group ? 1U : 0U);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, table->diagnostic_count);
    }
    for (size_t diagnostic_index = 0;
         status == SXML_STATUS_OK && diagnostic_index < table->diagnostic_count;
         diagnostic_index += 1U) {
        status = encode_annotation(writer, &table->diagnostics[diagnostic_index]);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, table->property_count);
    }
    for (size_t property_index = 0;
         status == SXML_STATUS_OK && property_index < table->property_count;
         property_index += 1U) {
        status = encode_annotation(writer, &table->properties[property_index]);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, table->phase_count);
    }
    for (size_t phase_index = 0; status == SXML_STATUS_OK && phase_index < table->phase_count;
         phase_index += 1U) {
        const sxml_schematron_phase_entry *phase = &table->phases[phase_index];
        status = encode_text_range(writer, phase->identifier);
        if (status == SXML_STATUS_OK) {
            status = encode_reference_list(writer, phase->patterns);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, table->namespace_count);
    }
    for (size_t namespace_index = 0;
         status == SXML_STATUS_OK && namespace_index < table->namespace_count * 2U;
         namespace_index += 1U) {
        status = encode_text_range(writer, table->namespace_texts[namespace_index]);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(writer, table->entry_count);
    }
    for (size_t entry_index = 0; status == SXML_STATUS_OK && entry_index < table->entry_count;
         entry_index += 1U) {
        status = encode_entry(writer, &table->entries[entry_index]);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, table->title);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, table->schema_version);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, table->schematron_edition);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, table->query_binding);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_text_range(writer, table->phase);
    }
    if (status == SXML_STATUS_OK) {
        const uint8_t flags = (uint8_t)((table->has_schematron_edition ? 1U : 0U) |
                                        (table->selects_phase ? 2U : 0U));
        status = sxml_binary_write_uint8(writer, flags);
    }
    return status;
}

typedef struct table_decode_request {
    sxml_allocator allocator;
    size_t document_count;
} table_decode_request;

static sxml_status decode_table(sxml_binary_reader *reader, const table_decode_request *request,
                                sxml_schematron_table *table) {
    memset(table, 0, sizeof(*table));
    const sxml_allocator allocator = request->allocator;
    sxml_byte_view text_store = {.bytes = NULL, .byte_count = 0};
    sxml_status status = sxml_binary_read_view(reader, &text_store);
    if (status == SXML_STATUS_OK && text_store.byte_count > SXML_PROGRAM_SCHEMATRON_MAX_TEXT_BYTES) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && text_store.byte_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = text_store.byte_count, .alignment = 1},
            &memory);
        if (status == SXML_STATUS_OK) {
            memcpy(memory, text_store.bytes, text_store.byte_count);
            table->text_bytes = (uint8_t *)memory;
            table->text_byte_count = text_store.byte_count;
            table->text_byte_capacity = text_store.byte_count;
        }
    }

    uint32_t reference_count = 0;
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(reader, &reference_count);
    }
    if (status == SXML_STATUS_OK && reference_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate_array(
            allocator,
            (sxml_array_allocation_request){.element_count = reference_count,
                                            .element_size = sizeof(uint32_t),
                                            .element_alignment = alignof(uint32_t)},
            &memory);
        table->references = (uint32_t *)memory;
        table->reference_count = status == SXML_STATUS_OK ? reference_count : 0;
        for (uint32_t reference_index = 0;
             status == SXML_STATUS_OK && reference_index < reference_count;
             reference_index += 1U) {
            status = read_uint32_value(reader, &table->references[reference_index]);
        }
    }

    uint32_t pattern_count = 0;
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(reader, &pattern_count);
    }
    if (status == SXML_STATUS_OK && pattern_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate_array(
            allocator,
            (sxml_array_allocation_request){
                .element_count = pattern_count,
                .element_size = sizeof(sxml_schematron_pattern_entry),
                .element_alignment = alignof(sxml_schematron_pattern_entry)},
            &memory);
        table->patterns = (sxml_schematron_pattern_entry *)memory;
        table->pattern_count = status == SXML_STATUS_OK ? pattern_count : 0;
        for (uint32_t pattern_index = 0;
             status == SXML_STATUS_OK && pattern_index < pattern_count; pattern_index += 1U) {
            sxml_schematron_pattern_entry *pattern = &table->patterns[pattern_index];
            uint8_t is_group_byte = 0;
            status = decode_text_range(reader, table->text_byte_count, &pattern->identifier);
            if (status == SXML_STATUS_OK) {
                status = decode_text_range(reader, table->text_byte_count, &pattern->name);
            }
            if (status == SXML_STATUS_OK) {
                status = decode_text_range(reader, table->text_byte_count, &pattern->role);
            }
            if (status == SXML_STATUS_OK) {
                status = decode_text_range(reader, table->text_byte_count, &pattern->documents);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_binary_read_uint8(reader, &is_group_byte);
            }
            pattern->is_group = is_group_byte != 0;
        }
    }

    uint32_t diagnostic_count = 0;
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(reader, &diagnostic_count);
    }
    if (status == SXML_STATUS_OK && diagnostic_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate_array(
            allocator,
            (sxml_array_allocation_request){
                .element_count = diagnostic_count,
                .element_size = sizeof(sxml_schematron_annotation_entry),
                .element_alignment = alignof(sxml_schematron_annotation_entry)},
            &memory);
        table->diagnostics = (sxml_schematron_annotation_entry *)memory;
        table->diagnostic_count = status == SXML_STATUS_OK ? diagnostic_count : 0;
        for (uint32_t diagnostic_index = 0;
             status == SXML_STATUS_OK && diagnostic_index < diagnostic_count;
             diagnostic_index += 1U) {
            status = decode_annotation(reader, table->text_byte_count,
                                       &table->diagnostics[diagnostic_index]);
        }
    }

    uint32_t property_count = 0;
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(reader, &property_count);
    }
    if (status == SXML_STATUS_OK && property_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate_array(
            allocator,
            (sxml_array_allocation_request){
                .element_count = property_count,
                .element_size = sizeof(sxml_schematron_annotation_entry),
                .element_alignment = alignof(sxml_schematron_annotation_entry)},
            &memory);
        table->properties = (sxml_schematron_annotation_entry *)memory;
        table->property_count = status == SXML_STATUS_OK ? property_count : 0;
        for (uint32_t property_index = 0;
             status == SXML_STATUS_OK && property_index < property_count; property_index += 1U) {
            status = decode_annotation(reader, table->text_byte_count,
                                       &table->properties[property_index]);
        }
    }

    uint32_t phase_count = 0;
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(reader, &phase_count);
    }
    if (status == SXML_STATUS_OK && phase_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate_array(
            allocator,
            (sxml_array_allocation_request){
                .element_count = phase_count,
                .element_size = sizeof(sxml_schematron_phase_entry),
                .element_alignment = alignof(sxml_schematron_phase_entry)},
            &memory);
        table->phases = (sxml_schematron_phase_entry *)memory;
        table->phase_count = status == SXML_STATUS_OK ? phase_count : 0;
        for (uint32_t phase_index = 0; status == SXML_STATUS_OK && phase_index < phase_count;
             phase_index += 1U) {
            sxml_schematron_phase_entry *phase = &table->phases[phase_index];
            status = decode_text_range(reader, table->text_byte_count, &phase->identifier);
            if (status == SXML_STATUS_OK) {
                status = decode_reference_list(reader, table->reference_count, &phase->patterns);
            }
            for (uint32_t offset = 0;
                 status == SXML_STATUS_OK && offset < phase->patterns.reference_count;
                 offset += 1U) {
                if (table->references[phase->patterns.first_reference + offset] >=
                    table->pattern_count) {
                    status = SXML_STATUS_MALFORMED_INPUT;
                }
            }
        }
    }

    uint32_t namespace_count = 0;
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(reader, &namespace_count);
    }
    if (status == SXML_STATUS_OK && namespace_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate_array(
            allocator,
            (sxml_array_allocation_request){.element_count = (size_t)namespace_count * 2U,
                                            .element_size = sizeof(sxml_schematron_text),
                                            .element_alignment = alignof(sxml_schematron_text)},
            &memory);
        table->namespace_texts = (sxml_schematron_text *)memory;
        table->namespace_count = status == SXML_STATUS_OK ? namespace_count : 0;
        for (size_t text_index = 0;
             status == SXML_STATUS_OK && text_index < (size_t)namespace_count * 2U;
             text_index += 1U) {
            status = decode_text_range(reader, table->text_byte_count,
                                       &table->namespace_texts[text_index]);
        }
    }

    uint32_t entry_count = 0;
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(reader, &entry_count);
    }
    if (status == SXML_STATUS_OK && entry_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate_array(
            allocator,
            (sxml_array_allocation_request){.element_count = entry_count,
                                            .element_size = sizeof(sxml_schematron_entry),
                                            .element_alignment = alignof(sxml_schematron_entry)},
            &memory);
        table->entries = (sxml_schematron_entry *)memory;
        table->entry_count = status == SXML_STATUS_OK ? entry_count : 0;
        const entry_decode_bounds bounds = {.text_byte_count = table->text_byte_count,
                                            .reference_count = table->reference_count,
                                            .pattern_count = table->pattern_count,
                                            .document_count = request->document_count};
        for (uint32_t entry_index = 0; status == SXML_STATUS_OK && entry_index < entry_count;
             entry_index += 1U) {
            sxml_schematron_entry *entry = &table->entries[entry_index];
            status = decode_entry(reader, &bounds, entry);
            for (uint32_t offset = 0;
                 status == SXML_STATUS_OK && offset < entry->diagnostics.reference_count;
                 offset += 1U) {
                if (table->references[entry->diagnostics.first_reference + offset] >=
                    table->diagnostic_count) {
                    status = SXML_STATUS_MALFORMED_INPUT;
                }
            }
            for (uint32_t offset = 0;
                 status == SXML_STATUS_OK && offset < entry->properties.reference_count;
                 offset += 1U) {
                if (table->references[entry->properties.first_reference + offset] >=
                    table->property_count) {
                    status = SXML_STATUS_MALFORMED_INPUT;
                }
            }
        }
    }

    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, table->text_byte_count, &table->title);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, table->text_byte_count, &table->schema_version);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, table->text_byte_count, &table->schematron_edition);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, table->text_byte_count, &table->query_binding);
    }
    if (status == SXML_STATUS_OK) {
        status = decode_text_range(reader, table->text_byte_count, &table->phase);
    }
    uint8_t flags = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_read_uint8(reader, &flags);
    }
    table->has_schematron_edition = (flags & 1U) != 0;
    table->selects_phase = (flags & 2U) != 0;
    if (status != SXML_STATUS_OK) {
        sxml_schematron_table_release(allocator, table);
    }
    return status;
}

static void release_document_uris(sxml_allocator allocator, sxml_byte_view *uris, size_t count) {
    for (size_t document_index = 0; uris != NULL && document_index < count; document_index += 1U) {
        sxml_allocator_release(allocator, (void *)uris[document_index].bytes);
    }
    sxml_allocator_release(allocator, uris);
}

sxml_program_view sxml_schematron_program(const sxml_schematron *schematron) {
    if (schematron == NULL) {
        return (sxml_program_view){.language = SXML_PROGRAM_LANGUAGE_NONE, .internal_unit = NULL};
    }
    sxml_schematron_snapshot snapshot;
    memset(&snapshot, 0, sizeof(snapshot));
    sxml_schematron_get_snapshot(schematron, &snapshot);
    if (snapshot.stylesheet == NULL) {
        return (sxml_program_view){.language = SXML_PROGRAM_LANGUAGE_NONE, .internal_unit = NULL};
    }
    sxml_xslt_stylesheet_snapshot stylesheet_snapshot;
    memset(&stylesheet_snapshot, 0, sizeof(stylesheet_snapshot));
    sxml_xslt_stylesheet_get_snapshot(snapshot.stylesheet, &stylesheet_snapshot);
    return (sxml_program_view){.language = SXML_PROGRAM_LANGUAGE_SCHEMATRON,
                               .internal_unit = stylesheet_snapshot.unit};
}

sxml_status sxml_schematron_save(const sxml_schematron *schematron,
                                 sxml_output_stream output_stream) {
    if (schematron == NULL || output_stream.operations == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_schematron_snapshot snapshot;
    memset(&snapshot, 0, sizeof(snapshot));
    sxml_schematron_get_snapshot(schematron, &snapshot);
    if (snapshot.processor == NULL || snapshot.stylesheet == NULL || snapshot.table == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_xslt_stylesheet_snapshot stylesheet_snapshot;
    memset(&stylesheet_snapshot, 0, sizeof(stylesheet_snapshot));
    sxml_xslt_stylesheet_get_snapshot(snapshot.stylesheet, &stylesheet_snapshot);
    if (stylesheet_snapshot.unit == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }

    sxml_program_encoder encoder;
    sxml_program_encoder_initialize(
        &encoder, &(sxml_program_encoder_configuration){
                      .allocator = snapshot.processor->allocator,
                      .processor = snapshot.processor,
                      .symbol_table = sxml_native_symbols_xslt(),
                      .language = SXML_PROGRAM_LANGUAGE_SCHEMATRON});
    sxml_status status = sxml_program_encode_xslt_body(&encoder, &stylesheet_snapshot);
    uint32_t fired_rules_name_id = 0;
    if (status == SXML_STATUS_OK) {
        status = sxml_program_encoder_intern_name(&encoder, snapshot.fired_rules_name,
                                                  &fired_rules_name_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder.body, fired_rules_name_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_binary_write_varuint(&encoder.body, snapshot.document_count);
    }
    for (size_t document_index = 0;
         status == SXML_STATUS_OK && document_index < snapshot.document_count;
         document_index += 1U) {
        status = sxml_binary_write_view(&encoder.body, snapshot.document_uris[document_index]);
    }
    if (status == SXML_STATUS_OK) {
        status = encode_table(&encoder.body, snapshot.table);
    }
    if (status == SXML_STATUS_OK) {
        const uint16_t flags =
            (uint16_t)((stylesheet_snapshot.unit->is_untrusted ? SXML_PROGRAM_FLAG_UNTRUSTED : 0U) |
                       (stylesheet_snapshot.unit->reads_source_locations
                            ? SXML_PROGRAM_FLAG_READS_SOURCE_LOCATIONS
                            : 0U));
        status = sxml_program_encoder_finish(
            &encoder, &(sxml_program_finish_request){.code_format = SXML_PROGRAM_CODE_FORMAT_BYTECODE,
                                                     .flags = flags,
                                                     .output_stream = output_stream});
    }
    sxml_program_encoder_release(&encoder);
    return status;
}

sxml_status sxml_schematron_load(sxml_allocator allocator,
                                 const sxml_program_load_request *request,
                                 sxml_schematron **schematron) {
    if (request == NULL || request->processor == NULL || schematron == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_processor *processor = request->processor;
    sxml_program_decoder decoder;
    sxml_status status = sxml_program_decoder_start(
        &decoder, &(sxml_program_decoder_configuration){
                      .allocator = processor->allocator,
                      .processor = processor,
                      .symbol_table = sxml_native_symbols_xslt(),
                      .expected_language = SXML_PROGRAM_LANGUAGE_SCHEMATRON,
                      .image_bytes = request->image_bytes});
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (decoder.header.code_format != SXML_PROGRAM_CODE_FORMAT_BYTECODE) {
        sxml_program_decoder_release(&decoder);
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }

    sxml_xslt_loaded_stylesheet loaded_stylesheet;
    memset(&loaded_stylesheet, 0, sizeof(loaded_stylesheet));
    sxml_schematron_loaded loaded;
    memset(&loaded, 0, sizeof(loaded));
    loaded.processor = processor;
    size_t decoded_uri_count = 0;

    status = sxml_program_decode_xslt_body(&decoder, &loaded_stylesheet);
    uint32_t fired_rules_name_id = 0;
    if (status == SXML_STATUS_OK) {
        status = read_uint32_value(&decoder.reader, &fired_rules_name_id);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_program_decoder_resolve_name(&decoder, fired_rules_name_id,
                                                   &loaded.fired_rules_name);
    }
    uint32_t document_count = 0;
    if (status == SXML_STATUS_OK) {
        status = read_bounded_count(&decoder.reader, &document_count);
    }
    if (status == SXML_STATUS_OK && document_count > 0) {
        void *memory = NULL;
        status = sxml_allocator_allocate_array(
            processor->allocator,
            (sxml_array_allocation_request){.element_count = document_count,
                                            .element_size = sizeof(sxml_byte_view),
                                            .element_alignment = alignof(sxml_byte_view)},
            &memory);
        loaded.document_uris = (sxml_byte_view *)memory;
        loaded.document_count = status == SXML_STATUS_OK ? document_count : 0;
        for (uint32_t document_index = 0;
             status == SXML_STATUS_OK && document_index < document_count; document_index += 1U) {
            sxml_byte_view raw_uri = {.bytes = NULL, .byte_count = 0};
            status = sxml_binary_read_view(&decoder.reader, &raw_uri);
            if (status == SXML_STATUS_OK && raw_uri.byte_count > 0) {
                void *uri_memory = NULL;
                status = sxml_allocator_allocate(
                    processor->allocator,
                    (sxml_allocation_request){.byte_count = raw_uri.byte_count, .alignment = 1},
                    &uri_memory);
                if (status == SXML_STATUS_OK) {
                    memcpy(uri_memory, raw_uri.bytes, raw_uri.byte_count);
                    loaded.document_uris[document_index] = (sxml_byte_view){
                        .bytes = (const uint8_t *)uri_memory, .byte_count = raw_uri.byte_count};
                }
            } else if (status == SXML_STATUS_OK) {
                loaded.document_uris[document_index] =
                    (sxml_byte_view){.bytes = NULL, .byte_count = 0};
            }
            if (status == SXML_STATUS_OK) {
                decoded_uri_count += 1U;
            }
        }
    }
    if (status == SXML_STATUS_OK) {
        status = decode_table(&decoder.reader,
                              &(table_decode_request){.allocator = processor->allocator,
                                                      .document_count = loaded.document_count},
                              &loaded.table);
    }
    if (status == SXML_STATUS_OK && decoder.reader.offset != decoder.reader.byte_count) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_xslt_stylesheet_create_from_loaded(processor->allocator, &loaded_stylesheet,
                                                         &loaded.stylesheet);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_schematron_create_from_loaded(allocator, &loaded, schematron);
    }
    if (status != SXML_STATUS_OK) {
        sxml_program_release_loaded_xslt(processor->allocator, &loaded_stylesheet);
        sxml_xslt_stylesheet_destroy(loaded.stylesheet);
        sxml_schematron_table_release(processor->allocator, &loaded.table);
        release_document_uris(processor->allocator, loaded.document_uris, decoded_uri_count);
    }
    sxml_program_decoder_release(&decoder);
    return status;
}
