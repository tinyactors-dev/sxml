/*
 * Multi-language SXML application bundles (include/sxml/bundle.h,
 * docs/BUNDLES.md).
 */
#include "sxml/bundle.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "gzip_internal.h"
#include "optional_feature_internal.h"
#include "sxml/name.h"
#include "sxml/tree.h"
#include "sxml/xdm.h"
#include "sxml/xml.h"
#include "tar_internal.h"
#include "xdm_internal.h"

enum {
    SXML_BUNDLE_FORMAT_VERSION = 1U,
    SXML_BUNDLE_DEFAULT_MAX_BYTES = 256U * 1024U * 1024U,
    SXML_BUNDLE_MAX_MANIFEST_BYTES = 4U * 1024U * 1024U,
    SXML_BUNDLE_READ_CHUNK_BYTES = 4096U,
};

static const sxml_byte_view sxml_bundle_manifest_path = SXML_BYTE_VIEW_INITIALIZER("sxml-bundle.xml");
static const sxml_byte_view sxml_bundle_namespace_uri =
    SXML_BYTE_VIEW_INITIALIZER("urn:sxml:bundle:1");

/* ----------------------------------------------------------- String helpers */

static int sxml_bundle_compare_views(sxml_byte_view left, sxml_byte_view right) {
    const size_t min_count = left.byte_count < right.byte_count ? left.byte_count : right.byte_count;
    if (min_count > 0) {
        const int diff = memcmp(left.bytes, right.bytes, min_count);
        if (diff != 0) {
            return diff;
        }
    }
    if (left.byte_count < right.byte_count) {
        return -1;
    }
    if (left.byte_count > right.byte_count) {
        return 1;
    }
    return 0;
}

static bool sxml_bundle_views_equal(sxml_byte_view left, sxml_byte_view right) {
    return left.byte_count == right.byte_count &&
           (left.byte_count == 0 || memcmp(left.bytes, right.bytes, left.byte_count) == 0);
}

static bool sxml_bundle_view_starts_with(sxml_byte_view text, sxml_byte_view prefix) {
    return prefix.byte_count <= text.byte_count &&
           (prefix.byte_count == 0 || memcmp(text.bytes, prefix.bytes, prefix.byte_count) == 0);
}

SXML_NODISCARD static sxml_status sxml_bundle_copy_view(sxml_allocator allocator,
                                                        sxml_byte_view source,
                                                        sxml_byte_view *out_copy) {
    *out_copy = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    if (source.byte_count == 0) {
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        allocator, (sxml_allocation_request){.byte_count = source.byte_count, .alignment = 1U},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    memcpy(memory, source.bytes, source.byte_count);
    *out_copy = (sxml_byte_view){.bytes = memory, .byte_count = source.byte_count};
    return SXML_STATUS_OK;
}

static sxml_byte_view sxml_bundle_kind_name(sxml_bundle_entry_kind kind) {
    switch (kind) {
    case SXML_BUNDLE_ENTRY_KIND_XPATH:
        return SXML_BYTE_VIEW_FROM_LITERAL("xpath");
    case SXML_BUNDLE_ENTRY_KIND_XQUERY:
        return SXML_BYTE_VIEW_FROM_LITERAL("xquery");
    case SXML_BUNDLE_ENTRY_KIND_XSLT:
        return SXML_BYTE_VIEW_FROM_LITERAL("xslt");
    case SXML_BUNDLE_ENTRY_KIND_SCHEMATRON:
        return SXML_BYTE_VIEW_FROM_LITERAL("schematron");
    case SXML_BUNDLE_ENTRY_KIND_XML:
        return SXML_BYTE_VIEW_FROM_LITERAL("xml");
    case SXML_BUNDLE_ENTRY_KIND_JSON:
        return SXML_BYTE_VIEW_FROM_LITERAL("json");
    case SXML_BUNDLE_ENTRY_KIND_TEXT:
        return SXML_BYTE_VIEW_FROM_LITERAL("text");
    case SXML_BUNDLE_ENTRY_KIND_BINARY:
        return SXML_BYTE_VIEW_FROM_LITERAL("binary");
    case SXML_BUNDLE_ENTRY_KIND_SCHEMA:
        return SXML_BYTE_VIEW_FROM_LITERAL("schema");
    case SXML_BUNDLE_ENTRY_KIND_IXML:
        return SXML_BYTE_VIEW_FROM_LITERAL("ixml");
    case SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA:
        return SXML_BYTE_VIEW_FROM_LITERAL("timezone-data");
    case SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA:
        return SXML_BYTE_VIEW_FROM_LITERAL("collation-data");
    case SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA:
        return SXML_BYTE_VIEW_FROM_LITERAL("locale-data");
    case SXML_BUNDLE_ENTRY_KIND_NONE:
        return SXML_BYTE_VIEW_FROM_LITERAL("binary");
    }
    return SXML_BYTE_VIEW_FROM_LITERAL("binary");
}

static sxml_bundle_entry_kind sxml_bundle_parse_kind(sxml_byte_view text) {
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("xpath"))) {
        return SXML_BUNDLE_ENTRY_KIND_XPATH;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("xquery"))) {
        return SXML_BUNDLE_ENTRY_KIND_XQUERY;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("xslt"))) {
        return SXML_BUNDLE_ENTRY_KIND_XSLT;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("schematron"))) {
        return SXML_BUNDLE_ENTRY_KIND_SCHEMATRON;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("xml"))) {
        return SXML_BUNDLE_ENTRY_KIND_XML;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("json"))) {
        return SXML_BUNDLE_ENTRY_KIND_JSON;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("text"))) {
        return SXML_BUNDLE_ENTRY_KIND_TEXT;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("binary"))) {
        return SXML_BUNDLE_ENTRY_KIND_BINARY;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("schema"))) {
        return SXML_BUNDLE_ENTRY_KIND_SCHEMA;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("ixml"))) {
        return SXML_BUNDLE_ENTRY_KIND_IXML;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("timezone-data"))) {
        return SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("collation-data"))) {
        return SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("locale-data"))) {
        return SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA;
    }
    return SXML_BUNDLE_ENTRY_KIND_NONE;
}

static sxml_byte_view sxml_bundle_encoding_name(sxml_bundle_entry_encoding encoding) {
    switch (encoding) {
    case SXML_BUNDLE_ENTRY_ENCODING_RAW:
        return SXML_BYTE_VIEW_FROM_LITERAL("raw");
    case SXML_BUNDLE_ENTRY_ENCODING_SXMLC:
        return SXML_BYTE_VIEW_FROM_LITERAL("sxmlc");
    case SXML_BUNDLE_ENTRY_ENCODING_EXI:
        return SXML_BYTE_VIEW_FROM_LITERAL("exi");
    }
    return SXML_BYTE_VIEW_FROM_LITERAL("raw");
}

static sxml_bundle_entry_encoding sxml_bundle_parse_encoding(sxml_byte_view text) {
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("sxmlc"))) {
        return SXML_BUNDLE_ENTRY_ENCODING_SXMLC;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("exi"))) {
        return SXML_BUNDLE_ENTRY_ENCODING_EXI;
    }
    return SXML_BUNDLE_ENTRY_ENCODING_RAW;
}

static sxml_byte_view sxml_bundle_language_name(sxml_program_language language) {
    switch (language) {
    case SXML_PROGRAM_LANGUAGE_XPATH:
        return SXML_BYTE_VIEW_FROM_LITERAL("xpath");
    case SXML_PROGRAM_LANGUAGE_XQUERY:
        return SXML_BYTE_VIEW_FROM_LITERAL("xquery");
    case SXML_PROGRAM_LANGUAGE_XSLT:
        return SXML_BYTE_VIEW_FROM_LITERAL("xslt");
    case SXML_PROGRAM_LANGUAGE_SCHEMATRON:
        return SXML_BYTE_VIEW_FROM_LITERAL("schematron");
    case SXML_PROGRAM_LANGUAGE_NONE:
        return SXML_BYTE_VIEW_FROM_LITERAL("");
    }
    return SXML_BYTE_VIEW_FROM_LITERAL("");
}

static sxml_program_language sxml_bundle_parse_language(sxml_byte_view text) {
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("xpath"))) {
        return SXML_PROGRAM_LANGUAGE_XPATH;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("xquery"))) {
        return SXML_PROGRAM_LANGUAGE_XQUERY;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("xslt"))) {
        return SXML_PROGRAM_LANGUAGE_XSLT;
    }
    if (sxml_bundle_views_equal(text, SXML_BYTE_VIEW_FROM_LITERAL("schematron"))) {
        return SXML_PROGRAM_LANGUAGE_SCHEMATRON;
    }
    return SXML_PROGRAM_LANGUAGE_NONE;
}

static uint32_t sxml_bundle_feature_bit(sxml_byte_view feature_name) {
    /* Pure static name table (D227): never call sxml_all_optional_features()
       here so VM-only binaries linking sxml_bundle_open do not pull in unused
       optional features or grammars. Bit positions match sxml_optional_feature_kind. */
    static const struct {
        const char *name;
        sxml_optional_feature_kind kind;
    } feature_table[] = {
        {"test", SXML_OPTIONAL_FEATURE_KIND_TEST},
        {"expath-binary", SXML_OPTIONAL_FEATURE_KIND_EXPATH_BINARY},
        {"expath-file", SXML_OPTIONAL_FEATURE_KIND_EXPATH_FILE},
        {"html", SXML_OPTIONAL_FEATURE_KIND_HTML},
        {"xslt-transform", SXML_OPTIONAL_FEATURE_KIND_XSLT_TRANSFORM},
        {"timezone-database", SXML_OPTIONAL_FEATURE_KIND_TIMEZONE_DATABASE},
        {"dtd-validation", SXML_OPTIONAL_FEATURE_KIND_DTD_VALIDATION},
        {"uca-collation", SXML_OPTIONAL_FEATURE_KIND_UCA_COLLATION},
        {"full-text", SXML_OPTIONAL_FEATURE_KIND_FULL_TEXT},
        {"invisible-xml", SXML_OPTIONAL_FEATURE_KIND_INVISIBLE_XML},
        {"localization", SXML_OPTIONAL_FEATURE_KIND_LOCALIZATION},
        {"builtin-schemas", SXML_OPTIONAL_FEATURE_KIND_BUILTIN_SCHEMAS},
        {"source-code", SXML_OPTIONAL_FEATURE_KIND_SOURCE_CODE},
        {"exi", SXML_OPTIONAL_FEATURE_KIND_EXI},
        {"graph", SXML_OPTIONAL_FEATURE_KIND_GRAPH},
        {"lex", SXML_OPTIONAL_FEATURE_KIND_LEX},
    };
    for (size_t index = 0U; index < sizeof(feature_table) / sizeof(feature_table[0]); index += 1U) {
        if (sxml_bundle_views_equal(feature_name,
                                    sxml_byte_view_from_c_string(feature_table[index].name))) {
            return UINT32_C(1) << (uint32_t)feature_table[index].kind;
        }
    }
    return 0U;
}

/* ----------------------------------------------------------- Bundle object */

typedef struct sxml_bundle_stored_entry {
    sxml_bundle_entry_info info;
    sxml_byte_view payload;
    bool owns_payload;
} sxml_bundle_stored_entry;

struct sxml_bundle {
    sxml_allocator allocator;
    sxml_bundle_info info;
    sxml_bundle_stored_entry *entries;
    size_t entry_count;
    size_t entry_capacity;
    /* Sorted by logical URI for O(log N) lookup. */
    size_t *uri_order;
    /* Loaded entries in URI order, for zero-copy collection resolution. */
    sxml_collection_member *sorted_members;
    size_t sorted_member_count;
};

static void sxml_bundle_release_entry(sxml_allocator allocator, sxml_bundle_stored_entry *entry) {
    sxml_allocator_release(allocator, (void *)entry->info.path.bytes);
    sxml_allocator_release(allocator, (void *)entry->info.uri.bytes);
    sxml_allocator_release(allocator, (void *)entry->info.media_type.bytes);
    sxml_allocator_release(allocator, (void *)entry->info.phase.bytes);
    if (entry->owns_payload) {
        sxml_allocator_release(allocator, (void *)entry->payload.bytes);
    }
}

void sxml_bundle_destroy(sxml_bundle *bundle) {
    if (bundle == NULL) {
        return;
    }
    const sxml_allocator allocator = bundle->allocator;
    sxml_allocator_release(allocator, (void *)bundle->info.name.bytes);
    sxml_allocator_release(allocator, (void *)bundle->info.base_uri.bytes);
    sxml_allocator_release(allocator, (void *)bundle->info.entrypoint_uri.bytes);
    for (size_t index = 0; index < bundle->entry_count; index += 1) {
        sxml_bundle_release_entry(allocator, &bundle->entries[index]);
    }
    sxml_allocator_release(allocator, bundle->entries);
    sxml_allocator_release(allocator, bundle->uri_order);
    sxml_allocator_release(allocator, bundle->sorted_members);
    sxml_allocator_release(allocator, bundle);
}

SXML_NODISCARD static sxml_status sxml_bundle_append_entry(sxml_bundle *bundle,
                                                           const sxml_bundle_stored_entry *entry) {
    if (bundle->entry_count == bundle->entry_capacity) {
        const size_t next_capacity = bundle->entry_capacity == 0 ? 16U : bundle->entry_capacity * 2U;
        void *grown = NULL;
        sxml_status status = sxml_allocator_allocate(
            bundle->allocator,
            (sxml_allocation_request){.byte_count = next_capacity * sizeof(sxml_bundle_stored_entry),
                                      .alignment = alignof(sxml_bundle_stored_entry)},
            &grown);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (bundle->entry_count > 0) {
            memcpy(grown, bundle->entries, bundle->entry_count * sizeof(sxml_bundle_stored_entry));
        }
        sxml_allocator_release(bundle->allocator, bundle->entries);
        bundle->entries = grown;
        bundle->entry_capacity = next_capacity;
    }
    bundle->entries[bundle->entry_count] = *entry;
    bundle->entry_count += 1;
    bundle->info.entry_count = bundle->entry_count;
    return SXML_STATUS_OK;
}

SXML_NODISCARD static sxml_status sxml_bundle_build_uri_index(sxml_bundle *bundle) {
    if (bundle->entry_count == 0) {
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        bundle->allocator,
        (sxml_allocation_request){.byte_count = bundle->entry_count * sizeof(size_t),
                                  .alignment = alignof(size_t)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    size_t *order = memory;
    /* Insertion sort into URI order (entries are typically 2..500; zero recursion). */
    for (size_t index = 0; index < bundle->entry_count; index += 1) {
        const sxml_byte_view key_uri = bundle->entries[index].info.uri;
        size_t position = index;
        while (position > 0 &&
               sxml_bundle_compare_views(bundle->entries[order[position - 1U]].info.uri, key_uri) >
                   0) {
            order[position] = order[position - 1U];
            position -= 1U;
        }
        order[position] = index;
    }
    bundle->uri_order = order;
    return SXML_STATUS_OK;
}

/* --------------------------------------------------- Manifest XML parser */

typedef enum sxml_manifest_element_kind {
    SXML_MANIFEST_ELEMENT_OTHER = 0,
    SXML_MANIFEST_ELEMENT_BUNDLE,
    SXML_MANIFEST_ELEMENT_ENTRYPOINT,
    SXML_MANIFEST_ELEMENT_REQUIRES,
    SXML_MANIFEST_ELEMENT_ENTRIES,
    SXML_MANIFEST_ELEMENT_ENTRY,
} sxml_manifest_element_kind;

typedef struct sxml_manifest_parser_state {
    sxml_bundle *bundle;
    sxml_name_pool *name_pool;
    size_t depth;
    sxml_manifest_element_kind current_element;
    bool saw_root;
    bool has_pending_entry;
    sxml_bundle_stored_entry pending_entry;
} sxml_manifest_parser_state;

static sxml_status sxml_manifest_start_document(void *state,
                                                const sxml_document_start_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status sxml_manifest_end_document(void *state) {
    (void)state;
    return SXML_STATUS_OK;
}

static sxml_status sxml_manifest_noop_namespace(void *state,
                                                const sxml_namespace_binding *binding) {
    (void)state;
    (void)binding;
    return SXML_STATUS_OK;
}

static sxml_status sxml_manifest_noop_text(void *state, const sxml_text_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status sxml_manifest_noop_comment(void *state, const sxml_comment_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status sxml_manifest_noop_pi(void *state,
                                         const sxml_processing_instruction_event *event) {
    (void)state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status sxml_manifest_noop_entity(void *state, const sxml_unparsed_entity *entity) {
    (void)state;
    (void)entity;
    return SXML_STATUS_OK;
}

static sxml_status sxml_manifest_start_element(void *raw_state,
                                               const sxml_element_start_event *event) {
    sxml_manifest_parser_state *state = raw_state;
    sxml_name_parts parts = {0};
    sxml_status status =
        sxml_name_pool_get_name_parts(state->name_pool, event->element_name, &parts);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_byte_view namespace_uri = {0};
    if (parts.namespace_uri.index != 0U) {
        status = sxml_name_pool_get_namespace_uri(state->name_pool, parts.namespace_uri,
                                                  &namespace_uri);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    state->depth += 1U;
    state->current_element = SXML_MANIFEST_ELEMENT_OTHER;
    if (!sxml_bundle_views_equal(namespace_uri, sxml_bundle_namespace_uri)) {
        if (state->depth == 1U) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        return SXML_STATUS_OK;
    }
    if (state->depth == 1U) {
        if (!sxml_bundle_views_equal(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("bundle"))) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        state->saw_root = true;
        state->current_element = SXML_MANIFEST_ELEMENT_BUNDLE;
    } else if (state->depth == 2U) {
        if (sxml_bundle_views_equal(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("entrypoint"))) {
            state->current_element = SXML_MANIFEST_ELEMENT_ENTRYPOINT;
        } else if (sxml_bundle_views_equal(parts.local_name,
                                           SXML_BYTE_VIEW_FROM_LITERAL("requires"))) {
            state->current_element = SXML_MANIFEST_ELEMENT_REQUIRES;
        } else if (sxml_bundle_views_equal(parts.local_name,
                                           SXML_BYTE_VIEW_FROM_LITERAL("entries"))) {
            state->current_element = SXML_MANIFEST_ELEMENT_ENTRIES;
        }
    } else if (state->depth == 3U &&
               sxml_bundle_views_equal(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("entry"))) {
        state->current_element = SXML_MANIFEST_ELEMENT_ENTRY;
        memset(&state->pending_entry, 0, sizeof state->pending_entry);
        state->has_pending_entry = true;
    }
    return SXML_STATUS_OK;
}

static sxml_status sxml_manifest_add_attribute(void *raw_state,
                                               const sxml_attribute_event *event) {
    sxml_manifest_parser_state *state = raw_state;
    sxml_name_parts parts = {0};
    sxml_status status =
        sxml_name_pool_get_name_parts(state->name_pool, event->attribute_name, &parts);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (parts.namespace_uri.index != 0U) {
        return SXML_STATUS_OK;
    }
    const sxml_allocator allocator = state->bundle->allocator;
    const sxml_byte_view value = event->attribute_value;
    switch (state->current_element) {
    case SXML_MANIFEST_ELEMENT_BUNDLE:
        if (sxml_bundle_views_equal(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("version"))) {
            if (!sxml_bundle_views_equal(value, SXML_BYTE_VIEW_FROM_LITERAL("1"))) {
                return SXML_STATUS_UNSUPPORTED_FEATURE;
            }
            state->bundle->info.format_version = SXML_BUNDLE_FORMAT_VERSION;
        } else if (sxml_bundle_views_equal(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("name"))) {
            sxml_allocator_release(allocator, (void *)state->bundle->info.name.bytes);
            return sxml_bundle_copy_view(allocator, value, &state->bundle->info.name);
        } else if (sxml_bundle_views_equal(parts.local_name,
                                           SXML_BYTE_VIEW_FROM_LITERAL("base-uri"))) {
            sxml_allocator_release(allocator, (void *)state->bundle->info.base_uri.bytes);
            return sxml_bundle_copy_view(allocator, value, &state->bundle->info.base_uri);
        }
        return SXML_STATUS_OK;
    case SXML_MANIFEST_ELEMENT_ENTRYPOINT:
        if (sxml_bundle_views_equal(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("uri"))) {
            sxml_allocator_release(allocator, (void *)state->bundle->info.entrypoint_uri.bytes);
            return sxml_bundle_copy_view(allocator, value, &state->bundle->info.entrypoint_uri);
        }
        if (sxml_bundle_views_equal(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("language"))) {
            state->bundle->info.entrypoint_language = sxml_bundle_parse_language(value);
        }
        return SXML_STATUS_OK;
    case SXML_MANIFEST_ELEMENT_REQUIRES:
        if (sxml_bundle_views_equal(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("feature"))) {
            state->bundle->info.required_optional_features_mask |= sxml_bundle_feature_bit(value);
        }
        return SXML_STATUS_OK;
    case SXML_MANIFEST_ELEMENT_ENTRY:
        if (sxml_bundle_views_equal(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("path"))) {
            sxml_allocator_release(allocator, (void *)state->pending_entry.info.path.bytes);
            return sxml_bundle_copy_view(allocator, value, &state->pending_entry.info.path);
        }
        if (sxml_bundle_views_equal(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("uri"))) {
            sxml_allocator_release(allocator, (void *)state->pending_entry.info.uri.bytes);
            return sxml_bundle_copy_view(allocator, value, &state->pending_entry.info.uri);
        }
        if (sxml_bundle_views_equal(parts.local_name, SXML_BYTE_VIEW_FROM_LITERAL("kind"))) {
            state->pending_entry.info.kind = sxml_bundle_parse_kind(value);
        } else if (sxml_bundle_views_equal(parts.local_name,
                                           SXML_BYTE_VIEW_FROM_LITERAL("encoding"))) {
            state->pending_entry.info.encoding = sxml_bundle_parse_encoding(value);
        } else if (sxml_bundle_views_equal(parts.local_name,
                                           SXML_BYTE_VIEW_FROM_LITERAL("media-type"))) {
            sxml_allocator_release(allocator, (void *)state->pending_entry.info.media_type.bytes);
            return sxml_bundle_copy_view(allocator, value, &state->pending_entry.info.media_type);
        } else if (sxml_bundle_views_equal(parts.local_name,
                                           SXML_BYTE_VIEW_FROM_LITERAL("phase"))) {
            sxml_allocator_release(allocator, (void *)state->pending_entry.info.phase.bytes);
            return sxml_bundle_copy_view(allocator, value, &state->pending_entry.info.phase);
        }
        return SXML_STATUS_OK;
    case SXML_MANIFEST_ELEMENT_ENTRIES:
    case SXML_MANIFEST_ELEMENT_OTHER:
        return SXML_STATUS_OK;
    }
    return SXML_STATUS_OK;
}

static sxml_status sxml_manifest_end_element(void *raw_state) {
    sxml_manifest_parser_state *state = raw_state;
    if (state->has_pending_entry && state->depth == 3U) {
        state->has_pending_entry = false;
        if (state->pending_entry.info.path.byte_count == 0 ||
            state->pending_entry.info.uri.byte_count == 0 ||
            state->pending_entry.info.kind == SXML_BUNDLE_ENTRY_KIND_NONE) {
            sxml_bundle_release_entry(state->bundle->allocator, &state->pending_entry);
            return SXML_STATUS_MALFORMED_INPUT;
        }
        /* Resolve relative entry URI against bundle/@base-uri when present. */
        if (state->bundle->info.base_uri.byte_count > 0 &&
            !sxml_uri_has_scheme(state->pending_entry.info.uri)) {
            sxml_uri_resolution resolved = {0};
            sxml_status uri_status = sxml_uri_resolve(
                &(sxml_uri_resolution_request){.base_uri = state->bundle->info.base_uri,
                                               .reference = state->pending_entry.info.uri,
                                               .allocator = state->bundle->allocator},
                &resolved);
            if (uri_status != SXML_STATUS_OK) {
                sxml_bundle_release_entry(state->bundle->allocator, &state->pending_entry);
                return uri_status;
            }
            sxml_allocator_release(state->bundle->allocator,
                                   (void *)state->pending_entry.info.uri.bytes);
            state->pending_entry.info.uri = resolved.uri;
        }
        sxml_status status = sxml_bundle_append_entry(state->bundle, &state->pending_entry);
        if (status != SXML_STATUS_OK) {
            sxml_bundle_release_entry(state->bundle->allocator, &state->pending_entry);
            return status;
        }
    }
    if (state->depth > 0) {
        state->depth -= 1U;
    }
    state->current_element = SXML_MANIFEST_ELEMENT_OTHER;
    return SXML_STATUS_OK;
}

static const sxml_tree_builder_operations sxml_manifest_builder_operations = {
    .start_document = sxml_manifest_start_document,
    .end_document = sxml_manifest_end_document,
    .start_element = sxml_manifest_start_element,
    .add_namespace_binding = sxml_manifest_noop_namespace,
    .add_attribute = sxml_manifest_add_attribute,
    .end_element = sxml_manifest_end_element,
    .add_text = sxml_manifest_noop_text,
    .add_comment = sxml_manifest_noop_comment,
    .add_processing_instruction = sxml_manifest_noop_pi,
    .add_unparsed_entity = sxml_manifest_noop_entity,
    .set_element_identity = NULL,
};

SXML_NODISCARD static sxml_status sxml_bundle_parse_manifest(sxml_bundle *bundle,
                                                             sxml_byte_view xml_bytes) {
    sxml_name_pool *name_pool = NULL;
    sxml_status status = sxml_name_pool_create(
        bundle->allocator, &(sxml_name_pool_configuration){.allocator = bundle->allocator},
        &name_pool);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_xml_parser *parser = NULL;
    status = sxml_xml_parser_create(
        bundle->allocator,
        &(sxml_xml_parser_configuration){.allocator = bundle->allocator, .name_pool = name_pool},
        &parser);
    if (status != SXML_STATUS_OK) {
        sxml_name_pool_destroy(name_pool);
        return status;
    }
    sxml_manifest_parser_state parser_state = {
        .bundle = bundle, .name_pool = name_pool, .depth = 0};
    status = sxml_xml_parser_parse(
        parser,
        &(sxml_xml_parse_request){.input = xml_bytes, .source_name = sxml_bundle_manifest_path},
        (sxml_tree_builder){.state = &parser_state,
                            .operations = &sxml_manifest_builder_operations});
    if (parser_state.has_pending_entry) {
        sxml_bundle_release_entry(bundle->allocator, &parser_state.pending_entry);
    }
    sxml_xml_parser_destroy(parser);
    sxml_name_pool_destroy(name_pool);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (!parser_state.saw_root || bundle->info.format_version == 0U) {
        return SXML_STATUS_MALFORMED_INPUT;
    }
    if (bundle->info.entrypoint_uri.byte_count > 0 && bundle->info.base_uri.byte_count > 0 &&
        !sxml_uri_has_scheme(bundle->info.entrypoint_uri)) {
        sxml_uri_resolution resolved = {0};
        status = sxml_uri_resolve(
            &(sxml_uri_resolution_request){.base_uri = bundle->info.base_uri,
                                           .reference = bundle->info.entrypoint_uri,
                                           .allocator = bundle->allocator},
            &resolved);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_allocator_release(bundle->allocator, (void *)bundle->info.entrypoint_uri.bytes);
        bundle->info.entrypoint_uri = resolved.uri;
    }
    return sxml_bundle_build_uri_index(bundle);
}

/* --------------------------------------------------- Streaming open/inspect */

typedef struct sxml_bundle_entry_read {
    sxml_allocator allocator;
    sxml_byte_reader reader;
    size_t expected_byte_count;
} sxml_bundle_entry_read;

SXML_NODISCARD static sxml_status sxml_bundle_read_entry_bytes(
    const sxml_bundle_entry_read *request, sxml_byte_view *out_bytes) {
    *out_bytes = (sxml_byte_view){.bytes = NULL, .byte_count = 0};
    if (request->expected_byte_count == 0) {
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        request->allocator,
        (sxml_allocation_request){.byte_count = request->expected_byte_count, .alignment = 1U},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint8_t *bytes = memory;
    size_t filled = 0;
    while (filled < request->expected_byte_count) {
        sxml_byte_reading reading = {0};
        status = request->reader.operations->read(
            request->reader.state,
            (sxml_memory_view){.bytes = bytes + filled,
                               .byte_count = request->expected_byte_count - filled},
            &reading);
        if (status != SXML_STATUS_OK) {
            sxml_allocator_release(request->allocator, bytes);
            return status;
        }
        filled += reading.byte_count;
        if (reading.is_end && filled < request->expected_byte_count) {
            sxml_allocator_release(request->allocator, bytes);
            return SXML_STATUS_UNEXPECTED_END_OF_INPUT;
        }
    }
    *out_bytes = (sxml_byte_view){.bytes = bytes, .byte_count = filled};
    return SXML_STATUS_OK;
}

typedef struct sxml_bundle_open_mode {
    bool inspect_only;
} sxml_bundle_open_mode;

enum {
    SXML_BUNDLE_MAX_SHEBANG_BYTES = 512U,
};

/*
 * Skips an optional POSIX shebang line (`#!...\n`, at most
 * SXML_BUNDLE_MAX_SHEBANG_BYTES bytes) at the start of a borrowed byte view
 * so executable `.fast` bundles open identically across every API.
 */
SXML_NODISCARD static sxml_status sxml_bundle_strip_shebang_view(sxml_byte_view input,
                                                                 sxml_byte_view *output) {
    if (input.byte_count >= 2U && input.bytes[0] == '#' && input.bytes[1] == '!') {
        const size_t limit = input.byte_count < SXML_BUNDLE_MAX_SHEBANG_BYTES
                                 ? input.byte_count
                                 : SXML_BUNDLE_MAX_SHEBANG_BYTES;
        for (size_t index = 2U; index < limit; index += 1U) {
            if (input.bytes[index] == '\n') {
                const size_t skip = index + 1U;
                *output = (sxml_byte_view){.bytes = input.bytes + skip,
                                           .byte_count = input.byte_count - skip};
                return SXML_STATUS_OK;
            }
        }
        return SXML_STATUS_MALFORMED_INPUT;
    }
    *output = input;
    return SXML_STATUS_OK;
}

typedef struct sxml_bundle_shebang_reader {
    sxml_byte_reader upstream;
    uint8_t prefix[2];
    size_t prefix_count;
    size_t prefix_offset;
    bool initialized;
    bool reached_end;
} sxml_bundle_shebang_reader;

typedef struct sxml_bundle_shebang_byte {
    uint8_t value;
    bool is_end;
} sxml_bundle_shebang_byte;

SXML_NODISCARD static sxml_status sxml_bundle_shebang_read_one(
    sxml_bundle_shebang_reader *reader, sxml_bundle_shebang_byte *result) {
    *result = (sxml_bundle_shebang_byte){.value = 0U, .is_end = false};
    while (!reader->reached_end) {
        sxml_byte_reading reading = {0};
        const sxml_status status = reader->upstream.operations->read(
            reader->upstream.state, (sxml_memory_view){.bytes = &result->value, .byte_count = 1U},
            &reading);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (reading.byte_count > 0U) {
            if (reading.is_end) {
                reader->reached_end = true;
            }
            return SXML_STATUS_OK;
        }
        if (reading.is_end) {
            reader->reached_end = true;
            result->is_end = true;
            return SXML_STATUS_OK;
        }
    }
    result->is_end = true;
    return SXML_STATUS_OK;
}

SXML_NODISCARD static sxml_status sxml_bundle_shebang_initialize(
    sxml_bundle_shebang_reader *reader) {
    reader->initialized = true;
    while (reader->prefix_count < 2U) {
        sxml_bundle_shebang_byte next_byte = {0};
        const sxml_status status = sxml_bundle_shebang_read_one(reader, &next_byte);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (next_byte.is_end) {
            return SXML_STATUS_OK;
        }
        reader->prefix[reader->prefix_count] = next_byte.value;
        reader->prefix_count += 1U;
    }
    if (reader->prefix[0] != '#' || reader->prefix[1] != '!') {
        return SXML_STATUS_OK;
    }
    reader->prefix_count = 0U;
    for (size_t consumed = 2U; consumed < SXML_BUNDLE_MAX_SHEBANG_BYTES; consumed += 1U) {
        sxml_bundle_shebang_byte next_byte = {0};
        const sxml_status status = sxml_bundle_shebang_read_one(reader, &next_byte);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (next_byte.is_end) {
            return SXML_STATUS_MALFORMED_INPUT;
        }
        if (next_byte.value == '\n') {
            return SXML_STATUS_OK;
        }
    }
    return SXML_STATUS_MALFORMED_INPUT;
}

SXML_NODISCARD static sxml_status sxml_bundle_shebang_reader_read(void *raw_state,
                                                                  sxml_memory_view target,
                                                                  sxml_byte_reading *reading) {
    sxml_bundle_shebang_reader *reader = raw_state;
    if (!reader->initialized) {
        const sxml_status status = sxml_bundle_shebang_initialize(reader);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    if (reader->prefix_offset < reader->prefix_count) {
        size_t available = reader->prefix_count - reader->prefix_offset;
        if (available > target.byte_count) {
            available = target.byte_count;
        }
        if (available > 0U) {
            memcpy(target.bytes, reader->prefix + reader->prefix_offset, available);
            reader->prefix_offset += available;
        }
        *reading = (sxml_byte_reading){
            .byte_count = available,
            .is_end = reader->reached_end && reader->prefix_offset == reader->prefix_count};
        return SXML_STATUS_OK;
    }
    if (reader->reached_end) {
        *reading = (sxml_byte_reading){.byte_count = 0U, .is_end = true};
        return SXML_STATUS_OK;
    }
    return reader->upstream.operations->read(reader->upstream.state, target, reading);
}

static const sxml_byte_reader_operations sxml_bundle_shebang_reader_operations = {
    .read = sxml_bundle_shebang_reader_read,
};

SXML_NODISCARD static sxml_status sxml_bundle_open_internal(
    const sxml_bundle_open_request *request, sxml_bundle_open_mode mode,
    sxml_bundle **out_bundle) {
    if (request == NULL || out_bundle == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    const bool from_reader = request->reader.operations != NULL;
    if (!from_reader && request->bytes.bytes == NULL && request->bytes.byte_count > 0) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (from_reader && request->reader.operations->read == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *out_bundle = NULL;
    sxml_byte_view archive_bytes = request->bytes;
    if (!from_reader) {
        const sxml_status shebang_status =
            sxml_bundle_strip_shebang_view(request->bytes, &archive_bytes);
        if (shebang_status != SXML_STATUS_OK) {
            return shebang_status;
        }
    }
    const size_t max_bytes = request->maximum_uncompressed_byte_count == 0
                                 ? SXML_BUNDLE_DEFAULT_MAX_BYTES
                                 : request->maximum_uncompressed_byte_count;
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        request->allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_bundle),
                                  .alignment = alignof(sxml_bundle)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_bundle *bundle = memory;
    memset(bundle, 0, sizeof *bundle);
    bundle->allocator = request->allocator;

    sxml_byte_view_reader view_reader = {.view = archive_bytes, .offset = 0};
    sxml_bundle_shebang_reader shebang_reader = {.upstream = request->reader};
    const sxml_byte_reader raw_upstream =
        from_reader ? (sxml_byte_reader){.state = &shebang_reader,
                                         .operations = &sxml_bundle_shebang_reader_operations}
                    : sxml_byte_view_reader_as_byte_reader(&view_reader);
    sxml_auto_gzip_reader *auto_reader = NULL;
    sxml_tar_reader *tar_reader = NULL;
    status = sxml_auto_gzip_reader_create(
        &(sxml_auto_gzip_reader_configuration){.allocator = request->allocator,
                                               .upstream = raw_upstream,
                                               .maximum_output_byte_count = max_bytes},
        &auto_reader);
    if (status == SXML_STATUS_OK) {
        bundle->info.is_compressed = sxml_auto_gzip_reader_is_gzip(auto_reader) ? 1U : 0U;
        status = sxml_tar_reader_create(
            &(sxml_tar_reader_configuration){
                .allocator = request->allocator,
                .upstream = sxml_auto_gzip_reader_as_byte_reader(auto_reader)},
            &tar_reader);
    }
    /* Entry #1 MUST be sxml-bundle.xml for fail-fast streaming inspection. */
    sxml_tar_next_result first = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_tar_reader_next(tar_reader, &first);
    }
    if (status == SXML_STATUS_OK &&
        (first.has_entry == 0U ||
         !sxml_bundle_views_equal(first.header.path, sxml_bundle_manifest_path))) {
        status = SXML_STATUS_MALFORMED_INPUT;
    }
    if (status == SXML_STATUS_OK && first.header.byte_count > SXML_BUNDLE_MAX_MANIFEST_BYTES) {
        status = SXML_STATUS_LIMIT_EXCEEDED;
    }
    sxml_byte_view manifest_bytes = {0};
    if (status == SXML_STATUS_OK) {
        status = sxml_bundle_read_entry_bytes(
            &(sxml_bundle_entry_read){.allocator = request->allocator,
                                      .reader = sxml_tar_reader_entry_reader(tar_reader),
                                      .expected_byte_count = first.header.byte_count},
            &manifest_bytes);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_bundle_parse_manifest(bundle, manifest_bytes);
    }
    sxml_allocator_release(request->allocator, (void *)manifest_bytes.bytes);

    if (status == SXML_STATUS_OK && !mode.inspect_only) {
        const bool can_zero_copy = !from_reader && bundle->info.is_compressed == 0U;
        size_t retained_bytes = 0;
        for (;;) {
            sxml_tar_next_result next = {0};
            status = sxml_tar_reader_next(tar_reader, &next);
            if (status != SXML_STATUS_OK || next.has_entry == 0U) {
                break;
            }
            /* Match entry by manifest path. */
            sxml_bundle_stored_entry *matched = NULL;
            for (size_t index = 0; index < bundle->entry_count; index += 1) {
                if (sxml_bundle_views_equal(bundle->entries[index].info.path, next.header.path)) {
                    matched = &bundle->entries[index];
                    break;
                }
            }
            if (matched == NULL) {
                status = sxml_tar_reader_skip_entry(tar_reader);
                if (status != SXML_STATUS_OK) {
                    break;
                }
                continue;
            }
            matched->info.byte_count = next.header.byte_count;
            if (request->filter.include != NULL &&
                request->filter.include(request->filter.state, &matched->info) == 0U) {
                status = sxml_tar_reader_skip_entry(tar_reader);
                if (status != SXML_STATUS_OK) {
                    break;
                }
                continue;
            }
            if (next.header.byte_count > max_bytes - retained_bytes) {
                status = SXML_STATUS_LIMIT_EXCEEDED;
                break;
            }
            retained_bytes += next.header.byte_count;
            if (can_zero_copy && next.header.data_offset <= archive_bytes.byte_count &&
                next.header.byte_count <= archive_bytes.byte_count - next.header.data_offset) {
                matched->payload = (sxml_byte_view){
                    .bytes = archive_bytes.bytes + next.header.data_offset,
                    .byte_count = next.header.byte_count};
                matched->owns_payload = false;
                matched->info.is_loaded = 1U;
                status = sxml_tar_reader_skip_entry(tar_reader);
            } else {
                status = sxml_bundle_read_entry_bytes(
                    &(sxml_bundle_entry_read){.allocator = request->allocator,
                                              .reader = sxml_tar_reader_entry_reader(tar_reader),
                                              .expected_byte_count = next.header.byte_count},
                    &matched->payload);
                if (status == SXML_STATUS_OK) {
                    matched->owns_payload = true;
                    matched->info.is_loaded = 1U;
                }
            }
            if (status != SXML_STATUS_OK) {
                break;
            }
        }
    }

    if (status == SXML_STATUS_OK && !mode.inspect_only && bundle->entry_count > 0) {
        size_t loaded_count = 0;
        for (size_t index = 0; index < bundle->entry_count; index += 1) {
            if (bundle->entries[index].info.is_loaded != 0U) {
                loaded_count += 1U;
            }
        }
        if (loaded_count > 0) {
            void *member_memory = NULL;
            status = sxml_allocator_allocate(
                request->allocator,
                (sxml_allocation_request){
                    .byte_count = loaded_count * sizeof(sxml_collection_member),
                    .alignment = alignof(sxml_collection_member)},
                &member_memory);
            if (status == SXML_STATUS_OK) {
                sxml_collection_member *members = member_memory;
                size_t filled = 0;
                for (size_t order_index = 0; order_index < bundle->entry_count; order_index += 1) {
                    const sxml_bundle_stored_entry *entry =
                        &bundle->entries[bundle->uri_order[order_index]];
                    if (entry->info.is_loaded == 0U) {
                        continue;
                    }
                    sxml_byte_view media_type = entry->info.media_type;
                    if (media_type.byte_count == 0) {
                        if (entry->info.kind == SXML_BUNDLE_ENTRY_KIND_XML) {
                            media_type = SXML_BYTE_VIEW_FROM_LITERAL("application/xml");
                        } else if (entry->info.kind == SXML_BUNDLE_ENTRY_KIND_JSON) {
                            media_type = SXML_BYTE_VIEW_FROM_LITERAL("application/json");
                        } else if (entry->info.kind == SXML_BUNDLE_ENTRY_KIND_TEXT) {
                            media_type = SXML_BYTE_VIEW_FROM_LITERAL("text/plain");
                        }
                    }
                    members[filled] = (sxml_collection_member){
                        .uri = entry->info.uri, .media_type = media_type};
                    filled += 1U;
                }
                bundle->sorted_members = members;
                bundle->sorted_member_count = filled;
            }
        }
    }

    sxml_tar_reader_destroy(tar_reader);
    sxml_auto_gzip_reader_destroy(auto_reader);
    if (status != SXML_STATUS_OK) {
        sxml_bundle_destroy(bundle);
        return status;
    }
    *out_bundle = bundle;
    return SXML_STATUS_OK;
}

sxml_status sxml_bundle_inspect(const sxml_bundle_open_request *request, sxml_bundle **bundle) {
    return sxml_bundle_open_internal(request, (sxml_bundle_open_mode){.inspect_only = true}, bundle);
}

sxml_status sxml_bundle_open(const sxml_bundle_open_request *request, sxml_bundle **bundle) {
    return sxml_bundle_open_internal(request, (sxml_bundle_open_mode){.inspect_only = false},
                                     bundle);
}

/* ----------------------------------------------------- Bundle accessors */

sxml_status sxml_bundle_get_info(const sxml_bundle *bundle, sxml_bundle_info *info) {
    if (bundle == NULL || info == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *info = bundle->info;
    return SXML_STATUS_OK;
}

size_t sxml_bundle_entry_count(const sxml_bundle *bundle) {
    return bundle == NULL ? 0U : bundle->entry_count;
}

sxml_status sxml_bundle_get_entry(const sxml_bundle *bundle, size_t entry_index,
                                  sxml_bundle_entry_info *entry) {
    if (bundle == NULL || entry == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (entry_index >= bundle->entry_count) {
        return SXML_STATUS_INDEX_OUT_OF_RANGE;
    }
    *entry = bundle->entries[entry_index].info;
    return SXML_STATUS_OK;
}

sxml_status sxml_bundle_find_uri(const sxml_bundle *bundle, sxml_byte_view uri,
                                 size_t *entry_index) {
    if (bundle == NULL || entry_index == NULL || (uri.bytes == NULL && uri.byte_count > 0)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    size_t low = 0;
    size_t high = bundle->entry_count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2U;
        const size_t candidate = bundle->uri_order[middle];
        const int ordering = sxml_bundle_compare_views(bundle->entries[candidate].info.uri, uri);
        if (ordering < 0) {
            low = middle + 1U;
        } else if (ordering > 0) {
            high = middle;
        } else {
            *entry_index = candidate;
            return SXML_STATUS_OK;
        }
    }
    return SXML_STATUS_INDEX_OUT_OF_RANGE;
}

sxml_status sxml_bundle_read_entry(const sxml_bundle *bundle, size_t entry_index,
                                   sxml_byte_view *bytes) {
    if (bundle == NULL || bytes == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    if (entry_index >= bundle->entry_count) {
        return SXML_STATUS_INDEX_OUT_OF_RANGE;
    }
    const sxml_bundle_stored_entry *entry = &bundle->entries[entry_index];
    if (entry->info.is_loaded == 0U) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *bytes = entry->payload;
    return SXML_STATUS_OK;
}

/* ----------------------------------------------------- Resolver adapter */

struct sxml_bundle_resolver {
    sxml_allocator allocator;
    const sxml_bundle *bundle;
    sxml_resource_resolver fallback;
};

static sxml_status sxml_bundle_resolve_collection(const sxml_bundle *bundle,
                                                  const sxml_resource_request *request,
                                                  sxml_resource *resource) {
    if (bundle->sorted_member_count == 0) {
        return SXML_STATUS_INDEX_OUT_OF_RANGE;
    }
    const sxml_byte_view prefix = request->is_default_collection
                                      ? (sxml_byte_view){.bytes = NULL, .byte_count = 0}
                                      : (request->absolute_uri.byte_count > 0
                                             ? request->absolute_uri
                                             : request->uri_reference);
    /* Lower bound in sorted_members (lexicographically sorted by URI). */
    size_t low = 0;
    size_t high = bundle->sorted_member_count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2U;
        if (sxml_bundle_compare_views(bundle->sorted_members[middle].uri, prefix) < 0) {
            low = middle + 1U;
        } else {
            high = middle;
        }
    }
    size_t end = low;
    while (end < bundle->sorted_member_count &&
           sxml_bundle_view_starts_with(bundle->sorted_members[end].uri, prefix)) {
        end += 1U;
    }
    if (end == low) {
        return SXML_STATUS_INDEX_OUT_OF_RANGE;
    }
    resource->resource_form = SXML_RESOURCE_FORM_COLLECTION_MEMBERS;
    resource->collection_members =
        (sxml_collection_member_view){.members = bundle->sorted_members + low,
                                      .member_count = end - low};
    return SXML_STATUS_OK;
}

static bool sxml_bundle_owns_resource(const sxml_bundle *bundle, const sxml_resource *resource) {
    if (resource->resource_form == SXML_RESOURCE_FORM_COLLECTION_MEMBERS) {
        const sxml_collection_member *members = resource->collection_members.members;
        return bundle->sorted_members != NULL && members >= bundle->sorted_members &&
               members <= bundle->sorted_members + bundle->sorted_member_count;
    }
    if (resource->resource_form == SXML_RESOURCE_FORM_BYTES &&
        resource->resource_uri.byte_count > 0) {
        size_t entry_index = 0;
        if (sxml_bundle_find_uri(bundle, resource->resource_uri, &entry_index) == SXML_STATUS_OK) {
            return bundle->entries[entry_index].info.uri.bytes == resource->resource_uri.bytes;
        }
    }
    return false;
}

static sxml_status sxml_bundle_resolver_resolve(void *state, const sxml_resource_request *request,
                                                sxml_resource *resource) {
    sxml_bundle_resolver *resolver = state;
    memset(resource, 0, sizeof *resource);
    if (request->resource_kind == SXML_RESOURCE_KIND_COLLECTION ||
        request->resource_kind == SXML_RESOURCE_KIND_URI_COLLECTION) {
        const sxml_status collection_status =
            sxml_bundle_resolve_collection(resolver->bundle, request, resource);
        if (collection_status != SXML_STATUS_INDEX_OUT_OF_RANGE) {
            return collection_status;
        }
    } else {
        size_t entry_index = 0;
        sxml_status found = SXML_STATUS_INDEX_OUT_OF_RANGE;
        if (request->absolute_uri.byte_count > 0) {
            found = sxml_bundle_find_uri(resolver->bundle, request->absolute_uri, &entry_index);
        }
        if (found != SXML_STATUS_OK && request->uri_reference.byte_count > 0) {
            found = sxml_bundle_find_uri(resolver->bundle, request->uri_reference, &entry_index);
        }
        if (found == SXML_STATUS_OK) {
            const sxml_bundle_stored_entry *entry = &resolver->bundle->entries[entry_index];
            if (entry->info.is_loaded != 0U) {
                resource->resource_form = SXML_RESOURCE_FORM_BYTES;
                resource->content = entry->payload;
                resource->resource_uri = entry->info.uri;
                return SXML_STATUS_OK;
            }
        }
    }
    if (resolver->fallback.operations != NULL && resolver->fallback.operations->resolve != NULL) {
        return resolver->fallback.operations->resolve(resolver->fallback.state, request, resource);
    }
    resource->resource_form = SXML_RESOURCE_FORM_NONE;
    return SXML_STATUS_OK;
}

static void sxml_bundle_resolver_release_resource(void *state, const sxml_resource *resource) {
    sxml_bundle_resolver *resolver = state;
    if (sxml_bundle_owns_resource(resolver->bundle, resource)) {
        return;
    }
    if (resolver->fallback.operations != NULL && resolver->fallback.operations->release != NULL) {
        resolver->fallback.operations->release(resolver->fallback.state, resource);
    }
}

static const sxml_resource_resolver_operations sxml_bundle_resolver_operations = {
    .resolve = sxml_bundle_resolver_resolve,
    .release = sxml_bundle_resolver_release_resource,
};

sxml_status sxml_bundle_resolver_create(const sxml_bundle_resolver_configuration *configuration,
                                        sxml_bundle_resolver **out_resolver) {
    if (configuration == NULL || out_resolver == NULL || configuration->bundle == NULL) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    *out_resolver = NULL;
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        configuration->allocator,
        (sxml_allocation_request){.byte_count = sizeof(sxml_bundle_resolver),
                                  .alignment = alignof(sxml_bundle_resolver)},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    sxml_bundle_resolver *resolver = memory;
    *resolver = (sxml_bundle_resolver){.allocator = configuration->allocator,
                                       .bundle = configuration->bundle,
                                       .fallback = configuration->fallback};
    *out_resolver = resolver;
    return SXML_STATUS_OK;
}

void sxml_bundle_resolver_destroy(sxml_bundle_resolver *resolver) {
    if (resolver == NULL) {
        return;
    }
    const sxml_allocator allocator = resolver->allocator;
    sxml_allocator_release(allocator, resolver);
}

sxml_resource_resolver sxml_bundle_resolver_as_resource_resolver(sxml_bundle_resolver *resolver) {
    return (sxml_resource_resolver){.state = resolver,
                                    .operations = &sxml_bundle_resolver_operations};
}

/* ------------------------------------------------------- Streaming writer */

SXML_NODISCARD static sxml_status sxml_bundle_write_xml_escaped(sxml_output_stream sink,
                                                                sxml_byte_view text) {
    size_t chunk_start = 0;
    for (size_t index = 0; index < text.byte_count; index += 1) {
        sxml_byte_view replacement = {0};
        switch (text.bytes[index]) {
        case '&':
            replacement = SXML_BYTE_VIEW_FROM_LITERAL("&amp;");
            break;
        case '<':
            replacement = SXML_BYTE_VIEW_FROM_LITERAL("&lt;");
            break;
        case '>':
            replacement = SXML_BYTE_VIEW_FROM_LITERAL("&gt;");
            break;
        case '"':
            replacement = SXML_BYTE_VIEW_FROM_LITERAL("&quot;");
            break;
        default:
            continue;
        }
        if (index > chunk_start) {
            sxml_status status = sxml_output_stream_write(
                sink, (sxml_byte_view){.bytes = text.bytes + chunk_start,
                                       .byte_count = index - chunk_start});
            if (status != SXML_STATUS_OK) {
                return status;
            }
        }
        sxml_status status = sxml_output_stream_write(sink, replacement);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        chunk_start = index + 1U;
    }
    if (text.byte_count > chunk_start) {
        return sxml_output_stream_write(
            sink, (sxml_byte_view){.bytes = text.bytes + chunk_start,
                                   .byte_count = text.byte_count - chunk_start});
    }
    return SXML_STATUS_OK;
}

SXML_NODISCARD static sxml_status sxml_bundle_write_attribute(sxml_output_stream sink,
                                                              sxml_byte_view name,
                                                              sxml_byte_view value) {
    if (value.byte_count == 0) {
        return SXML_STATUS_OK;
    }
    sxml_status status = sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL(" "));
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, name);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL("=\""));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_bundle_write_xml_escaped(sink, value);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL("\""));
    }
    return status;
}

SXML_NODISCARD static sxml_status sxml_bundle_format_manifest(
    const sxml_bundle_write_request *request, sxml_output_buffer *buffer) {
    const sxml_output_stream sink = sxml_output_buffer_as_output_stream(buffer);
    sxml_status status = sxml_output_stream_write(
        sink, SXML_BYTE_VIEW_FROM_LITERAL("<bundle xmlns=\"urn:sxml:bundle:1\" version=\"1\""));
    if (status == SXML_STATUS_OK) {
        status = sxml_bundle_write_attribute(sink, SXML_BYTE_VIEW_FROM_LITERAL("name"),
                                             request->name);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_bundle_write_attribute(sink, SXML_BYTE_VIEW_FROM_LITERAL("base-uri"),
                                             request->base_uri);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL(">\n"));
    }
    if (status == SXML_STATUS_OK && request->entrypoint_uri.byte_count > 0) {
        status = sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL("  <entrypoint"));
        if (status == SXML_STATUS_OK) {
            status = sxml_bundle_write_attribute(sink, SXML_BYTE_VIEW_FROM_LITERAL("uri"),
                                                 request->entrypoint_uri);
        }
        if (status == SXML_STATUS_OK &&
            request->entrypoint_language != SXML_PROGRAM_LANGUAGE_NONE) {
            status = sxml_bundle_write_attribute(
                sink, SXML_BYTE_VIEW_FROM_LITERAL("language"),
                sxml_bundle_language_name(request->entrypoint_language));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL("/>\n"));
        }
    }
    for (size_t index = 0; status == SXML_STATUS_OK && index < request->required_feature_count;
         index += 1) {
        status = sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL("  <requires"));
        if (status == SXML_STATUS_OK) {
            status = sxml_bundle_write_attribute(sink, SXML_BYTE_VIEW_FROM_LITERAL("feature"),
                                                 request->required_features[index]);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL("/>\n"));
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL("  <entries>\n"));
    }
    for (size_t index = 0; status == SXML_STATUS_OK && index < request->entry_count; index += 1) {
        const sxml_bundle_write_entry *entry = &request->entries[index];
        status = sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL("    <entry"));
        if (status == SXML_STATUS_OK) {
            status = sxml_bundle_write_attribute(sink, SXML_BYTE_VIEW_FROM_LITERAL("path"),
                                                 entry->path);
        }
        if (status == SXML_STATUS_OK) {
            status =
                sxml_bundle_write_attribute(sink, SXML_BYTE_VIEW_FROM_LITERAL("uri"), entry->uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_bundle_write_attribute(sink, SXML_BYTE_VIEW_FROM_LITERAL("kind"),
                                                 sxml_bundle_kind_name(entry->kind));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_bundle_write_attribute(sink, SXML_BYTE_VIEW_FROM_LITERAL("encoding"),
                                                 sxml_bundle_encoding_name(entry->encoding));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_bundle_write_attribute(sink, SXML_BYTE_VIEW_FROM_LITERAL("media-type"),
                                                 entry->media_type);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_bundle_write_attribute(sink, SXML_BYTE_VIEW_FROM_LITERAL("phase"),
                                                 entry->phase);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL("/>\n"));
        }
    }
    if (status == SXML_STATUS_OK) {
        status =
            sxml_output_stream_write(sink, SXML_BYTE_VIEW_FROM_LITERAL("  </entries>\n</bundle>\n"));
    }
    return status;
}

sxml_status sxml_bundle_write(const sxml_bundle_write_request *request) {
    if (request == NULL || request->output_stream.operations == NULL ||
        request->output_stream.operations->write == NULL ||
        (request->entries == NULL && request->entry_count > 0) ||
        (request->required_features == NULL && request->required_feature_count > 0)) {
        return SXML_STATUS_INVALID_ARGUMENT;
    }
    sxml_output_buffer *manifest_buffer = NULL;
    sxml_status status = sxml_output_buffer_create(
        request->allocator, &(sxml_output_buffer_configuration){.allocator = request->allocator},
        &manifest_buffer);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    status = sxml_bundle_format_manifest(request, manifest_buffer);
    sxml_gzip_writer *gzip_writer = NULL;
    sxml_tar_writer *tar_writer = NULL;
    sxml_output_stream tar_sink = request->output_stream;
    if (status == SXML_STATUS_OK && request->compression == SXML_BUNDLE_COMPRESSION_GZIP) {
        status = sxml_gzip_writer_create(
            &(sxml_gzip_writer_configuration){.allocator = request->allocator,
                                              .downstream = request->output_stream},
            &gzip_writer);
        if (status == SXML_STATUS_OK) {
            tar_sink = sxml_gzip_writer_as_output_stream(gzip_writer);
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_tar_writer_create(
            &(sxml_tar_writer_configuration){.allocator = request->allocator,
                                             .downstream = tar_sink},
            &tar_writer);
    }
    /* Write sxml-bundle.xml first so streaming readers can fail fast. */
    if (status == SXML_STATUS_OK) {
        status = sxml_tar_writer_write_entry(
            tar_writer,
            &(sxml_tar_entry_write){.path = sxml_bundle_manifest_path,
                                    .content = sxml_output_buffer_get_bytes(manifest_buffer)});
    }
    for (size_t index = 0; status == SXML_STATUS_OK && index < request->entry_count; index += 1) {
        const sxml_bundle_write_entry *entry = &request->entries[index];
        if (sxml_bundle_views_equal(entry->path, sxml_bundle_manifest_path)) {
            status = SXML_STATUS_INVALID_ARGUMENT;
            break;
        }
        status = sxml_tar_writer_write_entry(
            tar_writer,
            &(sxml_tar_entry_write){.path = entry->path, .content = entry->content});
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_tar_writer_finish(tar_writer);
    }
    if (status == SXML_STATUS_OK && gzip_writer != NULL) {
        status = sxml_gzip_writer_finish(gzip_writer);
    }
    sxml_tar_writer_destroy(tar_writer);
    sxml_gzip_writer_destroy(gzip_writer);
    sxml_output_buffer_destroy(manifest_buffer);
    return status;
}
