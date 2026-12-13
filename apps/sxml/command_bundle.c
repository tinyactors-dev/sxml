/*
 * sxml bundle [--name=NAME] [--base-uri=URI] [--entrypoint=URI]
 * [--language=xpath|xquery|xslt|schematron] [--entry=URI=FILE]... [--uncompressed]
 * [--exi] [--format=fast|c|text|json|xml] [--symbol=NAME] [--inspect]
 * [--allow-file-access] [--output=FILE] [--force] [INPUT]...
 *
 * Builds or inspects a multi-language SXML application bundle (`.fast`, docs/BUNDLES.md).
 *   - Build mode: `sxml bundle --entry=main.xq=src/main.xq ... -o app.fast`
 *     (compiling XPath, XQuery, XSLT, and Schematron entries to `.sxmlc`, XML
 *     entries to `$EXI` when `--exi` is set, and compressing by default unless
 *     `--uncompressed` is passed).
 *   - Inspect mode: `sxml bundle inspect app.fast [--format=text|json|xml]`
 *     or `sxml bundle --inspect app.fast [--format=text|json|xml]` streams
 *     ONLY `fast.xml` without decompressing the rest of the bundle.
 */
#include "cli_arguments.h"
#include "program.h"
#include "query_command.h"
#include "sxml/bundle.h"
#include "sxml/exi.h"
#include "sxml/name.h"
#include "sxml/program.h"
#include "sxml/schematron.h"
#include "sxml/tree.h"
#include "sxml/xml.h"
#include "sxml/xpath.h"
#include "sxml/xquery.h"
#include "sxml/xslt.h"

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SXML_TEXT(literal) SXML_BYTE_VIEW_FROM_LITERAL(literal)

static const sxml_byte_view sxml_bundle_languages[] = {
    SXML_BYTE_VIEW_INITIALIZER("xpath"),
    SXML_BYTE_VIEW_INITIALIZER("xquery"),
    SXML_BYTE_VIEW_INITIALIZER("xslt"),
    SXML_BYTE_VIEW_INITIALIZER("schematron"),
};

static const sxml_byte_view sxml_bundle_formats[] = {
    SXML_BYTE_VIEW_INITIALIZER("fast"),
    SXML_BYTE_VIEW_INITIALIZER("c"),
    SXML_BYTE_VIEW_INITIALIZER("c-app"),
    SXML_BYTE_VIEW_INITIALIZER("exe"),
    SXML_BYTE_VIEW_INITIALIZER("text"),
    SXML_BYTE_VIEW_INITIALIZER("json"),
    SXML_BYTE_VIEW_INITIALIZER("xml"),
};

static const sxml_cli_option sxml_bundle_options[] = {
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("name"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("NAME"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Bundle name recorded in fast.xml"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("base-uri"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("URI"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Base URI for relative entry URIs"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("entrypoint"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("URI"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Default entry URI executed by sxml run"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("language"),
        .short_name = 'l',
        .value_kind = SXML_CLI_VALUE_KIND_CHOICE,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("LANGUAGE"),
        .choices = {.texts = sxml_bundle_languages,
                    .text_count = sizeof sxml_bundle_languages / sizeof sxml_bundle_languages[0]},
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Entrypoint language: xpath, xquery, xslt or schematron"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("entry"),
        .short_name = 'e',
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("URI=FILE"),
        .multiplicity = SXML_CLI_OPTION_REPEATABLE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Add FILE to the bundle at logical URI"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("uncompressed"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_NONE,
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Store entries uncompressed (for zero-copy mmap or C embedding)"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("executable"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_NONE,
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Prepend #!/usr/bin/env sxml and mark a .fast output executable"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("embed-sxml"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_NONE,
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "For c-app/exe: embed full SXML engine, compilers, and SXML_BE_SXML=1 CLI"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("sdk"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("DIR"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "SXML SDK directory (include/ and lib/) for --format=exe"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("cc"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("COMPILER"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "C compiler command for --format=exe (default: $CC or cc)"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("exi"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_NONE,
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Pre-encode XML data entries as EXI ($EXI)"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("inspect"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_NONE,
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("Inspect an existing .fast bundle manifest"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("format"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_CHOICE,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("FORMAT"),
        .choices = {.texts = sxml_bundle_formats,
                    .text_count = sizeof sxml_bundle_formats / sizeof sxml_bundle_formats[0]},
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Output format: fast, c, c-app, exe (build), or text, json, xml (inspect)"),
    },
    {
        .long_name = SXML_BYTE_VIEW_INITIALIZER("symbol"),
        .short_name = 0,
        .value_kind = SXML_CLI_VALUE_KIND_TEXT,
        .value_name = SXML_BYTE_VIEW_INITIALIZER("NAME"),
        .default_value = SXML_BYTE_VIEW_INITIALIZER("sxml_bundle_image"),
        .multiplicity = SXML_CLI_OPTION_AT_MOST_ONCE,
        .summary = SXML_BYTE_VIEW_INITIALIZER("C identifier name for --format=c"),
    },
    SXML_QUERY_FILE_ACCESS_OPTION,
    SXML_CODE_LANGUAGE_OPTION,
    SXML_QUERY_OUTPUT_OPTION,
    SXML_QUERY_FORCE_OPTION,
};

static const sxml_cli_positional sxml_bundle_positionals[] = {
    {
        .name = SXML_BYTE_VIEW_INITIALIZER("SOURCE"),
        .multiplicity = SXML_CLI_POSITIONAL_ZERO_OR_MORE,
        .summary = SXML_BYTE_VIEW_INITIALIZER(
            "Directory, fast.xml manifest, single source file, or `inspect BUNDLE`"),
    },
};

static const sxml_byte_view sxml_bundle_examples[] = {
    SXML_BYTE_VIEW_INITIALIZER("sxml bundle app/"),
    SXML_BYTE_VIEW_INITIALIZER("sxml bundle report.xq --executable"),
    SXML_BYTE_VIEW_INITIALIZER("sxml bundle app/ --format=exe"),
    SXML_BYTE_VIEW_INITIALIZER("sxml bundle app/ --format=exe --embed-sxml -o app-full"),
    SXML_BYTE_VIEW_INITIALIZER("sxml bundle inspect app.fast --format=json"),
};

/* ----------------------------------------------------------- View helpers */

static bool bundle_views_equal(sxml_byte_view left, sxml_byte_view right) {
    return left.byte_count == right.byte_count &&
           (left.byte_count == 0 || memcmp(left.bytes, right.bytes, left.byte_count) == 0);
}

static bool bundle_ends_with_ci(sxml_byte_view text, sxml_byte_view suffix) {
    if (suffix.byte_count > text.byte_count) {
        return false;
    }
    const size_t offset = text.byte_count - suffix.byte_count;
    for (size_t index = 0; index < suffix.byte_count; index += 1U) {
        uint8_t left = text.bytes[offset + index];
        uint8_t right = suffix.bytes[index];
        if (left >= 'A' && left <= 'Z') {
            left = (uint8_t)(left + ('a' - 'A'));
        }
        if (right >= 'A' && right <= 'Z') {
            right = (uint8_t)(right + ('a' - 'A'));
        }
        if (left != right) {
            return false;
        }
    }
    return true;
}

static sxml_byte_view bundle_kind_label(sxml_bundle_entry_kind kind) {
    switch (kind) {
    case SXML_BUNDLE_ENTRY_KIND_XPATH:
        return SXML_TEXT("xpath");
    case SXML_BUNDLE_ENTRY_KIND_XQUERY:
        return SXML_TEXT("xquery");
    case SXML_BUNDLE_ENTRY_KIND_XSLT:
        return SXML_TEXT("xslt");
    case SXML_BUNDLE_ENTRY_KIND_SCHEMATRON:
        return SXML_TEXT("schematron");
    case SXML_BUNDLE_ENTRY_KIND_XML:
        return SXML_TEXT("xml");
    case SXML_BUNDLE_ENTRY_KIND_JSON:
        return SXML_TEXT("json");
    case SXML_BUNDLE_ENTRY_KIND_TEXT:
        return SXML_TEXT("text");
    case SXML_BUNDLE_ENTRY_KIND_BINARY:
        return SXML_TEXT("binary");
    case SXML_BUNDLE_ENTRY_KIND_SCHEMA:
        return SXML_TEXT("schema");
    case SXML_BUNDLE_ENTRY_KIND_IXML:
        return SXML_TEXT("ixml");
    case SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA:
        return SXML_TEXT("timezone-data");
    case SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA:
        return SXML_TEXT("collation-data");
    case SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA:
        return SXML_TEXT("locale-data");
    case SXML_BUNDLE_ENTRY_KIND_NONE:
        return SXML_TEXT("binary");
    }
    return SXML_TEXT("binary");
}

static sxml_byte_view bundle_encoding_label(sxml_bundle_entry_encoding encoding) {
    switch (encoding) {
    case SXML_BUNDLE_ENTRY_ENCODING_RAW:
        return SXML_TEXT("raw");
    case SXML_BUNDLE_ENTRY_ENCODING_SXMLC:
        return SXML_TEXT("sxmlc");
    case SXML_BUNDLE_ENTRY_ENCODING_EXI:
        return SXML_TEXT("exi");
    }
    return SXML_TEXT("raw");
}

static sxml_byte_view bundle_language_label(sxml_program_language language) {
    switch (language) {
    case SXML_PROGRAM_LANGUAGE_XPATH:
        return SXML_TEXT("xpath");
    case SXML_PROGRAM_LANGUAGE_XQUERY:
        return SXML_TEXT("xquery");
    case SXML_PROGRAM_LANGUAGE_XSLT:
        return SXML_TEXT("xslt");
    case SXML_PROGRAM_LANGUAGE_SCHEMATRON:
        return SXML_TEXT("schematron");
    case SXML_PROGRAM_LANGUAGE_NONE:
        return SXML_TEXT("");
    }
    return SXML_TEXT("");
}

static sxml_program_language bundle_parse_language(sxml_byte_view text) {
    if (bundle_views_equal(text, SXML_TEXT("xpath"))) {
        return SXML_PROGRAM_LANGUAGE_XPATH;
    }
    if (bundle_views_equal(text, SXML_TEXT("xquery"))) {
        return SXML_PROGRAM_LANGUAGE_XQUERY;
    }
    if (bundle_views_equal(text, SXML_TEXT("xslt"))) {
        return SXML_PROGRAM_LANGUAGE_XSLT;
    }
    if (bundle_views_equal(text, SXML_TEXT("schematron"))) {
        return SXML_PROGRAM_LANGUAGE_SCHEMATRON;
    }
    return SXML_PROGRAM_LANGUAGE_NONE;
}

static sxml_bundle_entry_kind bundle_parse_kind(sxml_byte_view text) {
    if (bundle_views_equal(text, SXML_TEXT("xpath"))) {
        return SXML_BUNDLE_ENTRY_KIND_XPATH;
    }
    if (bundle_views_equal(text, SXML_TEXT("xquery"))) {
        return SXML_BUNDLE_ENTRY_KIND_XQUERY;
    }
    if (bundle_views_equal(text, SXML_TEXT("xslt"))) {
        return SXML_BUNDLE_ENTRY_KIND_XSLT;
    }
    if (bundle_views_equal(text, SXML_TEXT("schematron"))) {
        return SXML_BUNDLE_ENTRY_KIND_SCHEMATRON;
    }
    if (bundle_views_equal(text, SXML_TEXT("xml"))) {
        return SXML_BUNDLE_ENTRY_KIND_XML;
    }
    if (bundle_views_equal(text, SXML_TEXT("json"))) {
        return SXML_BUNDLE_ENTRY_KIND_JSON;
    }
    if (bundle_views_equal(text, SXML_TEXT("text")) ||
        bundle_views_equal(text, SXML_TEXT("xquery-module"))) {
        return SXML_BUNDLE_ENTRY_KIND_TEXT;
    }
    if (bundle_views_equal(text, SXML_TEXT("binary"))) {
        return SXML_BUNDLE_ENTRY_KIND_BINARY;
    }
    if (bundle_views_equal(text, SXML_TEXT("schema")) ||
        bundle_views_equal(text, SXML_TEXT("xsd"))) {
        return SXML_BUNDLE_ENTRY_KIND_SCHEMA;
    }
    if (bundle_views_equal(text, SXML_TEXT("ixml"))) {
        return SXML_BUNDLE_ENTRY_KIND_IXML;
    }
    if (bundle_views_equal(text, SXML_TEXT("timezone-data"))) {
        return SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA;
    }
    if (bundle_views_equal(text, SXML_TEXT("collation-data"))) {
        return SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA;
    }
    if (bundle_views_equal(text, SXML_TEXT("locale-data"))) {
        return SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA;
    }
    return SXML_BUNDLE_ENTRY_KIND_NONE;
}

static sxml_bundle_entry_encoding bundle_parse_encoding(sxml_byte_view text) {
    if (bundle_views_equal(text, SXML_TEXT("sxmlc"))) {
        return SXML_BUNDLE_ENTRY_ENCODING_SXMLC;
    }
    if (bundle_views_equal(text, SXML_TEXT("exi"))) {
        return SXML_BUNDLE_ENTRY_ENCODING_EXI;
    }
    return SXML_BUNDLE_ENTRY_ENCODING_RAW;
}

static sxml_bundle_entry_kind bundle_infer_kind(sxml_byte_view path) {
    if (bundle_ends_with_ci(path, SXML_TEXT(".xpath")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".xp"))) {
        return SXML_BUNDLE_ENTRY_KIND_XPATH;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".xq")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".xqy")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".xquery"))) {
        return SXML_BUNDLE_ENTRY_KIND_XQUERY;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".xqm"))) {
        return SXML_BUNDLE_ENTRY_KIND_TEXT;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".xsl")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".xslt"))) {
        return SXML_BUNDLE_ENTRY_KIND_XSLT;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".sch")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".schematron"))) {
        return SXML_BUNDLE_ENTRY_KIND_SCHEMATRON;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".xsd"))) {
        return SXML_BUNDLE_ENTRY_KIND_SCHEMA;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".ixml"))) {
        return SXML_BUNDLE_ENTRY_KIND_IXML;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".xml")) ||
        bundle_ends_with_ci(path, SXML_TEXT(".exi"))) {
        return SXML_BUNDLE_ENTRY_KIND_XML;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".json"))) {
        return SXML_BUNDLE_ENTRY_KIND_JSON;
    }
    if (bundle_ends_with_ci(path, SXML_TEXT(".txt"))) {
        return SXML_BUNDLE_ENTRY_KIND_TEXT;
    }
    return SXML_BUNDLE_ENTRY_KIND_BINARY;
}

static sxml_program_language bundle_language_for_kind(sxml_bundle_entry_kind kind) {
    switch (kind) {
    case SXML_BUNDLE_ENTRY_KIND_XPATH:
        return SXML_PROGRAM_LANGUAGE_XPATH;
    case SXML_BUNDLE_ENTRY_KIND_XQUERY:
        return SXML_PROGRAM_LANGUAGE_XQUERY;
    case SXML_BUNDLE_ENTRY_KIND_XSLT:
        return SXML_PROGRAM_LANGUAGE_XSLT;
    case SXML_BUNDLE_ENTRY_KIND_SCHEMATRON:
        return SXML_PROGRAM_LANGUAGE_SCHEMATRON;
    case SXML_BUNDLE_ENTRY_KIND_NONE:
    case SXML_BUNDLE_ENTRY_KIND_XML:
    case SXML_BUNDLE_ENTRY_KIND_JSON:
    case SXML_BUNDLE_ENTRY_KIND_TEXT:
    case SXML_BUNDLE_ENTRY_KIND_BINARY:
    case SXML_BUNDLE_ENTRY_KIND_SCHEMA:
    case SXML_BUNDLE_ENTRY_KIND_IXML:
    case SXML_BUNDLE_ENTRY_KIND_TIMEZONE_DATA:
    case SXML_BUNDLE_ENTRY_KIND_COLLATION_DATA:
    case SXML_BUNDLE_ENTRY_KIND_LOCALE_DATA:
        return SXML_PROGRAM_LANGUAGE_NONE;
    }
    return SXML_PROGRAM_LANGUAGE_NONE;
}

/* ------------------------------------------------------- Inspect formatting */

static sxml_status write_json_escaped(sxml_output_stream sink, sxml_byte_view text) {
    sxml_status status = sxml_output_stream_write(sink, SXML_TEXT("\""));
    for (size_t index = 0; status == SXML_STATUS_OK && index < text.byte_count; index += 1U) {
        const uint8_t byte = text.bytes[index];
        if (byte == '"') {
            status = sxml_output_stream_write(sink, SXML_TEXT("\\\""));
        } else if (byte == '\\') {
            status = sxml_output_stream_write(sink, SXML_TEXT("\\\\"));
        } else if (byte == '\n') {
            status = sxml_output_stream_write(sink, SXML_TEXT("\\n"));
        } else if (byte == '\r') {
            status = sxml_output_stream_write(sink, SXML_TEXT("\\r"));
        } else if (byte == '\t') {
            status = sxml_output_stream_write(sink, SXML_TEXT("\\t"));
        } else {
            status = sxml_output_stream_write(sink, (sxml_byte_view){.bytes = &byte, .byte_count = 1U});
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, SXML_TEXT("\""));
    }
    return status;
}

static sxml_status write_xml_escaped(sxml_output_stream sink, sxml_byte_view text) {
    for (size_t index = 0; index < text.byte_count; index += 1U) {
        const uint8_t byte = text.bytes[index];
        sxml_byte_view replacement = {.bytes = &byte, .byte_count = 1U};
        if (byte == '&') {
            replacement = SXML_TEXT("&amp;");
        } else if (byte == '<') {
            replacement = SXML_TEXT("&lt;");
        } else if (byte == '>') {
            replacement = SXML_TEXT("&gt;");
        } else if (byte == '"') {
            replacement = SXML_TEXT("&quot;");
        }
        const sxml_status status = sxml_output_stream_write(sink, replacement);
        if (status != SXML_STATUS_OK) {
            return status;
        }
    }
    return SXML_STATUS_OK;
}

static sxml_status emit_inspect_report(const sxml_bundle *bundle, sxml_byte_view format,
                                       sxml_output_stream sink) {
    sxml_bundle_info info = {0};
    sxml_status status = sxml_bundle_get_info(bundle, &info);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    const size_t count = sxml_bundle_entry_count(bundle);
    if (bundle_views_equal(format, SXML_TEXT("json"))) {
        status = sxml_output_stream_write(sink, SXML_TEXT("{\"formatVersion\":1,\"name\":"));
        if (status == SXML_STATUS_OK) {
            status = write_json_escaped(sink, info.name);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT(",\"baseUri\":"));
        }
        if (status == SXML_STATUS_OK) {
            status = write_json_escaped(sink, info.base_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT(",\"entrypointUri\":"));
        }
        if (status == SXML_STATUS_OK) {
            status = write_json_escaped(sink, info.entrypoint_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT(",\"entrypointLanguage\":"));
        }
        if (status == SXML_STATUS_OK) {
            status = write_json_escaped(sink, bundle_language_label(info.entrypoint_language));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(
                sink, info.is_compressed != 0U ? SXML_TEXT(",\"compressed\":true,\"entries\":[")
                                               : SXML_TEXT(",\"compressed\":false,\"entries\":["));
        }
        for (size_t index = 0; status == SXML_STATUS_OK && index < count; index += 1U) {
            sxml_bundle_entry_info entry = {0};
            status = sxml_bundle_get_entry(bundle, index, &entry);
            if (status == SXML_STATUS_OK && index > 0U) {
                status = sxml_output_stream_write(sink, SXML_TEXT(","));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("{\"path\":"));
            }
            if (status == SXML_STATUS_OK) {
                status = write_json_escaped(sink, entry.path);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT(",\"uri\":"));
            }
            if (status == SXML_STATUS_OK) {
                status = write_json_escaped(sink, entry.uri);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT(",\"kind\":"));
            }
            if (status == SXML_STATUS_OK) {
                status = write_json_escaped(sink, bundle_kind_label(entry.kind));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT(",\"encoding\":"));
            }
            if (status == SXML_STATUS_OK) {
                status = write_json_escaped(sink, bundle_encoding_label(entry.encoding));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("}"));
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("]}\n"));
        }
        return status;
    }
    if (bundle_views_equal(format, SXML_TEXT("xml"))) {
        status = sxml_output_stream_write(
            sink, SXML_TEXT("<bundle xmlns=\"urn:sxml:fast:1\" version=\"1\" name=\""));
        if (status == SXML_STATUS_OK) {
            status = write_xml_escaped(sink, info.name);
        }
        if (status == SXML_STATUS_OK && info.base_uri.byte_count > 0U) {
            status = sxml_output_stream_write(sink, SXML_TEXT("\" base-uri=\""));
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, info.base_uri);
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(
                sink, info.is_compressed != 0U ? SXML_TEXT("\" compressed=\"true\">\n")
                                               : SXML_TEXT("\" compressed=\"false\">\n"));
        }
        if (status == SXML_STATUS_OK && info.entrypoint_uri.byte_count > 0U) {
            status = sxml_output_stream_write(sink, SXML_TEXT("  <entrypoint uri=\""));
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, info.entrypoint_uri);
            }
            if (status == SXML_STATUS_OK && info.entrypoint_language != SXML_PROGRAM_LANGUAGE_NONE) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\" language=\""));
                if (status == SXML_STATUS_OK) {
                    status = write_xml_escaped(sink, bundle_language_label(info.entrypoint_language));
                }
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\"/>\n"));
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("  <entries>\n"));
        }
        for (size_t index = 0; status == SXML_STATUS_OK && index < count; index += 1U) {
            sxml_bundle_entry_info entry = {0};
            status = sxml_bundle_get_entry(bundle, index, &entry);
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("    <entry path=\""));
            }
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, entry.path);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\" uri=\""));
            }
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, entry.uri);
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\" kind=\""));
            }
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, bundle_kind_label(entry.kind));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\" encoding=\""));
            }
            if (status == SXML_STATUS_OK) {
                status = write_xml_escaped(sink, bundle_encoding_label(entry.encoding));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT("\"/>\n"));
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("  </entries>\n</bundle>\n"));
        }
        return status;
    }
    /* Default: text */
    status = sxml_output_stream_write(sink, SXML_TEXT("bundle: "));
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, info.name.byte_count > 0U ? info.name : SXML_TEXT("(unnamed)"));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(
            sink, info.is_compressed != 0U ? SXML_TEXT(" (compressed)\n")
                                           : SXML_TEXT(" (uncompressed)\n"));
    }
    if (status == SXML_STATUS_OK && info.base_uri.byte_count > 0U) {
        status = sxml_output_stream_write(sink, SXML_TEXT("base-uri: "));
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, info.base_uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("\n"));
        }
    }
    if (status == SXML_STATUS_OK && info.entrypoint_uri.byte_count > 0U) {
        status = sxml_output_stream_write(sink, SXML_TEXT("entrypoint: "));
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, info.entrypoint_uri);
        }
        if (status == SXML_STATUS_OK && info.entrypoint_language != SXML_PROGRAM_LANGUAGE_NONE) {
            status = sxml_output_stream_write(sink, SXML_TEXT(" ("));
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, bundle_language_label(info.entrypoint_language));
            }
            if (status == SXML_STATUS_OK) {
                status = sxml_output_stream_write(sink, SXML_TEXT(")"));
            }
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("\n"));
        }
    }
    for (size_t index = 0; status == SXML_STATUS_OK && index < count; index += 1U) {
        sxml_bundle_entry_info entry = {0};
        status = sxml_bundle_get_entry(bundle, index, &entry);
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("  "));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, bundle_kind_label(entry.kind));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT(" ["));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, bundle_encoding_label(entry.encoding));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("] "));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, entry.uri);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT(" -> "));
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, entry.path);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(sink, SXML_TEXT("\n"));
        }
    }
    return status;
}

static bool bundle_find_option(const sxml_cli_invocation *invocation, sxml_byte_view name,
                               sxml_byte_view *value) {
    sxml_cli_option_match match = {0};
    if (sxml_cli_arguments_find_option(
            invocation->arguments,
            (sxml_cli_option_lookup){.long_name = name, .occurrence_index = 0}, &match) !=
            SXML_STATUS_OK ||
        !match.is_present) {
        return false;
    }
    *value = match.value;
    return true;
}

static sxml_cli_exit_code bundle_report_error(const sxml_cli_invocation *invocation,
                                              sxml_byte_view target, sxml_byte_view message) {
    sxml_cli_writer *error = invocation->standard_error;
    sxml_cli_writer_write(error, invocation->program->name);
    sxml_cli_writer_write(error, SXML_TEXT(" bundle: "));
    sxml_cli_writer_write(error, message);
    if (target.byte_count > 0U) {
        sxml_cli_writer_write(error, SXML_TEXT(" "));
        sxml_cli_writer_write_quoted(error, target);
    }
    sxml_cli_writer_write_byte(error, '\n');
    return SXML_CLI_EXIT_OPERATION_FAILED;
}

static sxml_cli_exit_code run_bundle_inspect(const sxml_cli_invocation *invocation,
                                             sxml_byte_view bundle_path) {
    sxml_byte_view format = SXML_TEXT("text");
    sxml_byte_view format_option = {0};
    if (bundle_find_option(invocation, SXML_TEXT("format"), &format_option)) {
        format = format_option;
    }
    if (!bundle_views_equal(format, SXML_TEXT("text")) &&
        !bundle_views_equal(format, SXML_TEXT("json")) &&
        !bundle_views_equal(format, SXML_TEXT("xml"))) {
        return sxml_cli_invocation_report_usage_error(
            invocation, SXML_TEXT("inspect supports --format=text, json or xml"));
    }

    sxml_bundle *bundle = NULL;
    sxml_status status = SXML_STATUS_OK;
    const bool is_stdin = bundle_views_equal(bundle_path, SXML_TEXT("-"));
    if (!is_stdin && sxml_cli_file_reader_streams(invocation->file_reader)) {
        /* Fail-fast streaming inspect straight from disk! */
        sxml_byte_reader file_stream = {0};
        status = sxml_cli_file_reader_open(
            invocation->file_reader,
            &(sxml_cli_file_read_request){.allocator = invocation->allocator, .path = bundle_path},
            &file_stream);
        if (status != SXML_STATUS_OK) {
            (void)bundle_report_error(invocation, bundle_path, SXML_TEXT("cannot open"));
            return SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
        }
        status = sxml_bundle_inspect(
            &(sxml_bundle_open_request){.allocator = invocation->allocator, .reader = file_stream},
            &bundle);
        sxml_cli_file_reader_close(invocation->file_reader, file_stream);
    } else {
        sxml_byte_view archive_bytes = {0};
        status = sxml_cli_file_reader_read(
            invocation->file_reader,
            &(sxml_cli_file_read_request){.allocator = invocation->allocator, .path = bundle_path},
            &archive_bytes);
        if (status != SXML_STATUS_OK) {
            (void)bundle_report_error(invocation, bundle_path, SXML_TEXT("cannot read"));
            return SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
        }
        status = sxml_bundle_inspect(
            &(sxml_bundle_open_request){.allocator = invocation->allocator, .bytes = archive_bytes},
            &bundle);
        sxml_allocator_release(invocation->allocator, (void *)archive_bytes.bytes);
    }
    if (status != SXML_STATUS_OK) {
        return bundle_report_error(invocation, bundle_path, SXML_TEXT("invalid bundle"));
    }

    sxml_query_run run;
    memset(&run, 0, sizeof run);
    run.invocation = invocation;
    run.command_name = SXML_TEXT("bundle");
    run.parameter_binding = SXML_PARAMETER_BINDING_NONE;
    sxml_cli_exit_code exit_code = sxml_query_run_start(&run);
    if (exit_code == SXML_CLI_EXIT_SUCCESS) {
        status = emit_inspect_report(bundle, format, sxml_query_run_output_stream(&run));
        if (status != SXML_STATUS_OK) {
            exit_code = SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
        }
    }
    exit_code = sxml_query_run_finish(&run, exit_code);
    sxml_bundle_destroy(bundle);
    return exit_code;
}

/* ----------------------------------------------------------- Build helpers */

typedef struct prepared_bundle_entry {
    sxml_bundle_write_entry write_entry;
    sxml_byte_view source_file;
    bool owns_path;
    bool owns_uri;
    bool owns_content;
    sxml_output_buffer *compiled_buffer;
} prepared_bundle_entry;

static void release_prepared_entries(sxml_allocator allocator, prepared_bundle_entry *entries,
                                     size_t count) {
    for (size_t index = 0; index < count; index += 1U) {
        if (entries[index].owns_path) {
            sxml_allocator_release(allocator, (void *)entries[index].write_entry.path.bytes);
        }
        if (entries[index].owns_uri) {
            sxml_allocator_release(allocator, (void *)entries[index].write_entry.uri.bytes);
        }
        if (entries[index].owns_content) {
            sxml_allocator_release(allocator, (void *)entries[index].write_entry.content.bytes);
        }
        sxml_output_buffer_destroy(entries[index].compiled_buffer);
    }
    sxml_allocator_release(allocator, entries);
}

typedef struct archive_path_request {
    sxml_allocator allocator;
    sxml_byte_view uri;
    sxml_byte_view suffix;
} archive_path_request;

static sxml_status allocate_archive_path(const archive_path_request *request,
                                         sxml_byte_view *out_path) {
    const sxml_byte_view uri = request->uri;
    const sxml_byte_view suffix = request->suffix;
    /* Strip scheme://host/ or leading slashes to form a clean relative tar path. */
    size_t start = 0;
    for (size_t index = 0; index + 2U < uri.byte_count; index += 1U) {
        if (uri.bytes[index] == ':' && uri.bytes[index + 1U] == '/' && uri.bytes[index + 2U] == '/') {
            start = index + 3U;
            while (start < uri.byte_count && uri.bytes[start] != '/') {
                start += 1U;
            }
            break;
        }
    }
    while (start < uri.byte_count && uri.bytes[start] == '/') {
        start += 1U;
    }
    sxml_byte_view stem = {.bytes = uri.bytes + start, .byte_count = uri.byte_count - start};
    if (stem.byte_count == 0U) {
        stem = SXML_TEXT("entry");
    }
    const size_t total = stem.byte_count + suffix.byte_count;
    void *memory = NULL;
    sxml_status status = sxml_allocator_allocate(
        request->allocator, (sxml_allocation_request){.byte_count = total, .alignment = 1U},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint8_t *bytes = memory;
    for (size_t index = 0; index < stem.byte_count; index += 1U) {
        uint8_t byte_value = stem.bytes[index];
        if (byte_value == ':' || byte_value == '\\') {
            byte_value = '_';
        }
        bytes[index] = byte_value;
    }
    if (suffix.byte_count > 0U) {
        memcpy(bytes + stem.byte_count, suffix.bytes, suffix.byte_count);
    }
    *out_path = (sxml_byte_view){.bytes = bytes, .byte_count = total};
    return SXML_STATUS_OK;
}

static sxml_status compile_entry_payload(sxml_query_run *run, prepared_bundle_entry *entry,
                                         sxml_error_record *error_record) {
    const sxml_allocator allocator = run->invocation->allocator;
    const sxml_byte_view raw = entry->write_entry.content;
    const sxml_program_language language = bundle_language_for_kind(entry->write_entry.kind);
    if (language != SXML_PROGRAM_LANGUAGE_NONE) {
        if (sxml_program_image_has_magic(raw)) {
            entry->write_entry.encoding = SXML_BUNDLE_ENTRY_ENCODING_SXMLC;
            return SXML_STATUS_OK;
        }
        sxml_status status = sxml_output_buffer_create(
            allocator, &(sxml_output_buffer_configuration){.allocator = allocator},
            &entry->compiled_buffer);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        const sxml_output_stream stream = sxml_output_buffer_as_output_stream(entry->compiled_buffer);
        switch (language) {
        case SXML_PROGRAM_LANGUAGE_XPATH: {
            sxml_xpath_expression *expr = NULL;
            status = sxml_xpath_expression_create(
                allocator,
                &(sxml_xpath_expression_configuration){.processor = run->processor,
                                                       .expression_text = raw,
                                                       .source_name = entry->source_file,
                                                       .error_record = error_record},
                &expr);
            if (status == SXML_STATUS_OK) {
                status = sxml_xpath_expression_save(expr, stream);
            }
            sxml_xpath_expression_destroy(expr);
            break;
        }
        case SXML_PROGRAM_LANGUAGE_XQUERY: {
            sxml_xquery_query *query = NULL;
            status = sxml_xquery_query_create(
                allocator,
                &(sxml_xquery_query_configuration){.processor = run->processor,
                                                   .expression_text = raw,
                                                   .source_name = entry->source_file,
                                                   .error_record = error_record},
                &query);
            if (status == SXML_STATUS_OK) {
                status = sxml_xquery_query_save(query, stream);
            }
            sxml_xquery_query_destroy(query);
            break;
        }
        case SXML_PROGRAM_LANGUAGE_XSLT: {
            sxml_xslt_stylesheet *sheet = NULL;
            status = sxml_xslt_stylesheet_create(
                allocator,
                &(sxml_xslt_stylesheet_configuration){
                    .processor = run->processor,
                    .principal_module_source = SXML_XSLT_PRINCIPAL_MODULE_SOURCE_TEXT,
                    .principal_module_text = raw,
                    .source_name = entry->source_file,
                    .error_record = error_record},
                &sheet);
            if (status == SXML_STATUS_OK) {
                status = sxml_xslt_stylesheet_save(sheet, stream);
            }
            sxml_xslt_stylesheet_destroy(sheet);
            break;
        }
        case SXML_PROGRAM_LANGUAGE_SCHEMATRON: {
            sxml_schematron *schematron = NULL;
            status = sxml_schematron_create(
                allocator,
                &(sxml_schematron_configuration){
                    .processor = run->processor,
                    .document_source = SXML_SCHEMATRON_DOCUMENT_SOURCE_TEXT,
                    .document_text = raw,
                    .document_uri = entry->write_entry.uri,
                    .phase_id = entry->write_entry.phase,
                    .error_record = error_record},
                &schematron);
            if (status == SXML_STATUS_OK) {
                status = sxml_schematron_save(schematron, stream);
            }
            sxml_schematron_destroy(schematron);
            break;
        }
        case SXML_PROGRAM_LANGUAGE_NONE:
            break;
        }
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (entry->owns_content) {
            sxml_allocator_release(allocator, (void *)entry->write_entry.content.bytes);
            entry->owns_content = false;
        }
        entry->write_entry.content = sxml_output_buffer_get_bytes(entry->compiled_buffer);
        entry->write_entry.encoding = SXML_BUNDLE_ENTRY_ENCODING_SXMLC;
        return SXML_STATUS_OK;
    }

    if (entry->write_entry.kind == SXML_BUNDLE_ENTRY_KIND_XML &&
        entry->write_entry.encoding == SXML_BUNDLE_ENTRY_ENCODING_EXI) {
        if (raw.byte_count >= 4U && memcmp(raw.bytes, "$EXI", 4U) == 0) {
            return SXML_STATUS_OK;
        }
        sxml_item doc = {0};
        sxml_status status = sxml_processor_parse_document(
            run->processor,
            &(sxml_xml_parse_request){.input = raw, .source_name = entry->source_file}, &doc);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        sxml_node_reference root = {0};
        status = sxml_item_get_node(doc, &root);
        sxml_exi_encoder *encoder = NULL;
        if (status == SXML_STATUS_OK) {
            status = sxml_exi_encoder_create(
                allocator, &(sxml_exi_encoder_configuration){.allocator = allocator}, &encoder);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_buffer_create(
                allocator, &(sxml_output_buffer_configuration){.allocator = allocator},
                &entry->compiled_buffer);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_exi_encoder_encode(
                encoder,
                &(sxml_exi_encode_request){
                    .root = root,
                    .header_options = {.includes_cookie = true, .includes_options = true}},
                sxml_output_buffer_as_output_stream(entry->compiled_buffer));
        }
        sxml_exi_encoder_destroy(encoder);
        sxml_item_release(doc);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (entry->owns_content) {
            sxml_allocator_release(allocator, (void *)entry->write_entry.content.bytes);
            entry->owns_content = false;
        }
        entry->write_entry.content = sxml_output_buffer_get_bytes(entry->compiled_buffer);
    }
    return SXML_STATUS_OK;
}

/* -------------------------------------------------- Standalone C/exe emit */

typedef struct bundle_feature_spec {
    const char *name;
    const char *header;
    const char *constructor;
} bundle_feature_spec;

/* Bit positions match sxml_optional_feature_kind (0..15). */
static const bundle_feature_spec bundle_feature_specs[] = {
    {"test", "sxml/processor.h", "sxml_test_optional_feature()"},
    {"expath-binary", "sxml/processor.h", "sxml_expath_binary_feature()"},
    {"expath-file", "sxml/processor.h", "sxml_expath_file_feature()"},
    {"html", "sxml/processor.h", "sxml_html_parser_feature()"},
    {"xslt-transform", "sxml/xslt.h", "sxml_xslt_transform_feature()"},
    {"timezone-database", "sxml/processor.h", "sxml_timezone_database_feature()"},
    {"dtd-validation", "sxml/schema.h", "sxml_dtd_validation_feature()"},
    {"uca-collation", "sxml/processor.h", "sxml_uca_collation_feature()"},
    {"full-text", "sxml/xquery.h", "sxml_full_text_feature()"},
    {"invisible-xml", "sxml/processor.h", "sxml_invisible_xml_feature()"},
    {"localization", "sxml/processor.h", "sxml_localization_feature()"},
    {"builtin-schemas", "sxml/schema.h", "sxml_builtin_schemas_feature()"},
    {"source-code", "sxml/processor.h", "sxml_source_code_feature()"},
    {"exi", "sxml/processor.h", "sxml_exi_feature()"},
    {"graph", "sxml/processor.h", "sxml_graph_feature()"},
    {"lex", "sxml/processor.h", "sxml_lex_feature()"},
};

static uint32_t bundle_feature_bit_for_name(sxml_byte_view feature_name) {
    for (size_t index = 0U;
         index < sizeof(bundle_feature_specs) / sizeof(bundle_feature_specs[0]); index += 1U) {
        if (bundle_views_equal(feature_name,
                               sxml_byte_view_from_c_string(bundle_feature_specs[index].name))) {
            return UINT32_C(1) << (uint32_t)index;
        }
    }
    return 0U;
}

static uint32_t bundle_collect_required_features(const prepared_bundle_entry *entries,
                                                 size_t entry_count) {
    uint32_t mask = 0U;
    bool has_xslt = false;
    bool has_non_xslt_program = false;
    for (size_t index = 0U; index < entry_count; index += 1U) {
        const sxml_bundle_write_entry *entry = &entries[index].write_entry;
        if (entry->encoding == SXML_BUNDLE_ENTRY_ENCODING_EXI) {
            mask |= bundle_feature_bit_for_name(SXML_TEXT("exi"));
        }
        if (entry->kind == SXML_BUNDLE_ENTRY_KIND_XSLT) {
            has_xslt = true;
        } else if (entry->kind == SXML_BUNDLE_ENTRY_KIND_XPATH ||
                   entry->kind == SXML_BUNDLE_ENTRY_KIND_XQUERY ||
                   entry->kind == SXML_BUNDLE_ENTRY_KIND_SCHEMATRON) {
            has_non_xslt_program = true;
        }
        if (entry->encoding == SXML_BUNDLE_ENTRY_ENCODING_SXMLC) {
            sxml_program_header_info header_info = {0};
            if (sxml_program_image_inspect(entry->content, &header_info) == SXML_STATUS_OK) {
                mask |= header_info.required_optional_features_mask;
            }
        }
    }
    if (has_xslt && has_non_xslt_program) {
        mask |= bundle_feature_bit_for_name(SXML_TEXT("xslt-transform"));
    }
    return mask;
}

static sxml_status bundle_write_decimal(sxml_output_stream sink, size_t number) {
    char digits[24];
    size_t digit_count = 0U;
    do {
        digits[digit_count] = (char)('0' + (number % 10U));
        digit_count += 1U;
        number /= 10U;
    } while (number > 0U);
    for (size_t reverse_index = 0U; reverse_index < digit_count / 2U; reverse_index += 1U) {
        const char swap = digits[reverse_index];
        digits[reverse_index] = digits[digit_count - 1U - reverse_index];
        digits[digit_count - 1U - reverse_index] = swap;
    }
    return sxml_output_stream_write(
        sink, (sxml_byte_view){.bytes = (const uint8_t *)digits, .byte_count = digit_count});
}

typedef struct bundle_c_app_request {
    sxml_byte_view archive_bytes;
    sxml_byte_view symbol_name;
    sxml_program_language entrypoint_language;
    uint32_t required_features_mask;
    uint32_t embed_sxml;
} bundle_c_app_request;

static sxml_status write_c_app_full(const bundle_c_app_request *request, sxml_output_stream sink) {
    sxml_status status = sxml_output_stream_write(
        sink, SXML_TEXT("/* Generated by `sxml bundle --format=c-app --embed-sxml`. */\n"
                        "#include <stddef.h>\n"
                        "#include <stdint.h>\n"
                        "#include \"sxml/embedded_app.h\"\n\n"));
    if (status == SXML_STATUS_OK) {
        status = sxml_program_image_write_c_source(
            &(sxml_program_c_source_request){.image_bytes = request->archive_bytes,
                                             .symbol_name = request->symbol_name},
            sink);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(
            sink, SXML_TEXT("\nint main(int argument_count, char **arguments) {\n"
                            "    return sxml_embedded_bundle_main(&(sxml_embedded_bundle_app){\n"
                            "        .bundle_bytes = {.bytes = "));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, request->symbol_name);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, SXML_TEXT(", .byte_count = sizeof("));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, request->symbol_name);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(
            sink, SXML_TEXT(")},\n"
                            "        .argument_count = argument_count,\n"
                            "        .arguments = arguments,\n"
                            "    });\n"
                            "}\n"));
    }
    return status;
}

static sxml_status write_c_app_vm(const bundle_c_app_request *request, sxml_output_stream sink) {
    const bool needs_xquery_header =
        request->entrypoint_language == SXML_PROGRAM_LANGUAGE_XQUERY ||
        (request->required_features_mask & bundle_feature_bit_for_name(SXML_TEXT("full-text"))) !=
            0U;
    const bool needs_xslt_header =
        request->entrypoint_language == SXML_PROGRAM_LANGUAGE_XSLT ||
        (request->required_features_mask &
         bundle_feature_bit_for_name(SXML_TEXT("xslt-transform"))) != 0U;
    const bool needs_schema_header =
        (request->required_features_mask &
         (bundle_feature_bit_for_name(SXML_TEXT("dtd-validation")) |
          bundle_feature_bit_for_name(SXML_TEXT("builtin-schemas")))) != 0U;

    sxml_status status = sxml_output_stream_write(
        sink, SXML_TEXT("/* Generated by `sxml bundle --format=c-app` (VM-only). */\n"
                        "#include <stdbool.h>\n"
                        "#include <stddef.h>\n"
                        "#include <stdint.h>\n"
                        "#include <stdio.h>\n"
                        "#include <stdlib.h>\n"
                        "#include <string.h>\n"
                        "#include \"sxml/bundle.h\"\n"
                        "#include \"sxml/memory.h\"\n"
                        "#include \"sxml/processor.h\"\n"
                        "#include \"sxml/program.h\"\n"
                        "#include \"sxml/serialize.h\"\n"
                        "#include \"sxml/xdm.h\"\n"));
    if (status == SXML_STATUS_OK &&
        request->entrypoint_language == SXML_PROGRAM_LANGUAGE_XPATH) {
        status = sxml_output_stream_write(sink, SXML_TEXT("#include \"sxml/xpath.h\"\n"));
    }
    if (status == SXML_STATUS_OK && needs_xquery_header) {
        status = sxml_output_stream_write(sink, SXML_TEXT("#include \"sxml/xquery.h\"\n"));
    }
    if (status == SXML_STATUS_OK && needs_xslt_header) {
        status = sxml_output_stream_write(sink, SXML_TEXT("#include \"sxml/xslt.h\"\n"));
    }
    if (status == SXML_STATUS_OK &&
        request->entrypoint_language == SXML_PROGRAM_LANGUAGE_SCHEMATRON) {
        status = sxml_output_stream_write(sink, SXML_TEXT("#include \"sxml/schematron.h\"\n"));
    }
    if (status == SXML_STATUS_OK && needs_schema_header) {
        status = sxml_output_stream_write(sink, SXML_TEXT("#include \"sxml/schema.h\"\n"));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, SXML_TEXT("\n"));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_program_image_write_c_source(
            &(sxml_program_c_source_request){.image_bytes = request->archive_bytes,
                                             .symbol_name = request->symbol_name},
            sink);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(
            sink,
            SXML_TEXT(
                "\nstatic sxml_status app_stdout_write(void *state, sxml_byte_view bytes) {\n"
                "    (void)state;\n"
                "    if (bytes.byte_count == 0U) { return SXML_STATUS_OK; }\n"
                "    return fwrite(bytes.bytes, 1U, bytes.byte_count, stdout) == bytes.byte_count\n"
                "               ? SXML_STATUS_OK : SXML_STATUS_INPUT_OUTPUT_FAILED;\n"
                "}\n"
                "static const sxml_output_stream_operations app_stdout_ops = {\n"
                "    .write = app_stdout_write,\n"
                "};\n"
                "static uint8_t *app_read_file(const char *path, size_t *out_size) {\n"
                "    FILE *file = strcmp(path, \"-\") == 0 ? stdin : fopen(path, \"rb\");\n"
                "    if (file == NULL) { return NULL; }\n"
                "    size_t capacity = 4096U, used = 0U;\n"
                "    uint8_t *buffer = malloc(capacity);\n"
                "    if (buffer == NULL) { if (file != stdin) { fclose(file); } return NULL; }\n"
                "    for (;;) {\n"
                "        if (used == capacity) {\n"
                "            capacity *= 2U;\n"
                "            uint8_t *grown = realloc(buffer, capacity);\n"
                "            if (grown == NULL) { free(buffer); if (file != stdin) { fclose(file); } return NULL; }\n"
                "            buffer = grown;\n"
                "        }\n"
                "        const size_t got = fread(buffer + used, 1U, capacity - used, file);\n"
                "        used += got;\n"
                "        if (got == 0U) { break; }\n"
                "    }\n"
                "    if (file != stdin) { fclose(file); }\n"
                "    *out_size = used;\n"
                "    return buffer;\n"
                "}\n\n"
                "int main(int argc, char **argv) {\n"
                "    const sxml_allocator allocator = sxml_default_allocator();\n"
                "    sxml_bundle *bundle = NULL;\n"
                "    if (sxml_bundle_open(&(sxml_bundle_open_request){\n"
                "            .allocator = allocator,\n"
                "            .bytes = {.bytes = "));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, request->symbol_name);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, SXML_TEXT(", .byte_count = sizeof("));
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(sink, request->symbol_name);
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(
            sink,
            SXML_TEXT(
                ")}}, &bundle) != SXML_STATUS_OK) {\n"
                "        fprintf(stderr, \"error: failed to open embedded bundle\\n\");\n"
                "        return 4;\n"
                "    }\n"
                "    sxml_bundle_info info = {0};\n"
                "    (void)sxml_bundle_get_info(bundle, &info);\n"
                "    sxml_byte_view entry_uri = info.entrypoint_uri;\n"
                "    const char *input_path = NULL;\n"
                "    sxml_serialization_method method = SXML_SERIALIZATION_METHOD_ADAPTIVE;\n"
                "    bool has_explicit_method = false;\n"
                "    for (int i = 1; i < argc; i += 1) {\n"
                "        if (strncmp(argv[i], \"--entry=\", 8U) == 0) {\n"
                "            entry_uri = sxml_byte_view_from_c_string(argv[i] + 8U);\n"
                "        } else if (strcmp(argv[i], \"--method=text\") == 0) {\n"
                "            method = SXML_SERIALIZATION_METHOD_TEXT; has_explicit_method = true;\n"
                "        } else if (strcmp(argv[i], \"--method=xml\") == 0) {\n"
                "            method = SXML_SERIALIZATION_METHOD_XML; has_explicit_method = true;\n"
                "        } else if (strcmp(argv[i], \"--method=json\") == 0) {\n"
                "            method = SXML_SERIALIZATION_METHOD_JSON; has_explicit_method = true;\n"
                "        } else if (input_path == NULL) {\n"
                "            input_path = argv[i];\n"
                "        }\n"
                "    }\n"
                "    size_t entry_index = 0U;\n"
                "    sxml_byte_view payload = {0};\n"
                "    if (entry_uri.byte_count == 0U ||\n"
                "        sxml_bundle_find_uri(bundle, entry_uri, &entry_index) != SXML_STATUS_OK ||\n"
                "        sxml_bundle_read_entry(bundle, entry_index, &payload) != SXML_STATUS_OK) {\n"
                "        fprintf(stderr, \"error: entrypoint not found in bundle\\n\");\n"
                "        sxml_bundle_destroy(bundle);\n"
                "        return 1;\n"
                "    }\n"));
    }

    size_t feature_emit_count = 0U;
    if (status == SXML_STATUS_OK) {
        status =
            sxml_output_stream_write(sink, SXML_TEXT("    sxml_optional_feature features[16];\n"));
        for (size_t spec_index = 0U;
             status == SXML_STATUS_OK &&
             spec_index < sizeof(bundle_feature_specs) / sizeof(bundle_feature_specs[0]);
             spec_index += 1U) {
            const uint32_t bit = UINT32_C(1) << (uint32_t)spec_index;
            if ((request->required_features_mask & bit) != 0U && feature_emit_count < 16U) {
                status = sxml_output_stream_write(sink, SXML_TEXT("    features["));
                if (status == SXML_STATUS_OK) {
                    status = bundle_write_decimal(sink, feature_emit_count);
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_output_stream_write(sink, SXML_TEXT("] = "));
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_output_stream_write(
                        sink,
                        sxml_byte_view_from_c_string(bundle_feature_specs[spec_index].constructor));
                }
                if (status == SXML_STATUS_OK) {
                    status = sxml_output_stream_write(sink, SXML_TEXT(";\n"));
                }
                feature_emit_count += 1U;
            }
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(
            sink,
            SXML_TEXT(
                "    sxml_bundle_resolver *bundle_resolver = NULL;\n"
                "    if (sxml_bundle_resolver_create(&(sxml_bundle_resolver_configuration){\n"
                "            .allocator = allocator, .bundle = bundle}, &bundle_resolver) != SXML_STATUS_OK) {\n"
                "        sxml_bundle_destroy(bundle);\n"
                "        return 4;\n"
                "    }\n"
                "    sxml_processor *processor = NULL;\n"
                "    if (sxml_processor_create(allocator, &(sxml_processor_configuration){\n"
                "            .allocator = allocator,\n"
                "            .optional_features = {.optional_features = features, .optional_feature_count = "));
        if (status == SXML_STATUS_OK) {
            status = bundle_write_decimal(sink, feature_emit_count);
        }
        if (status == SXML_STATUS_OK) {
            status = sxml_output_stream_write(
                sink,
                SXML_TEXT(
                    "U},\n"
                    "            .resource_resolver = sxml_bundle_resolver_as_resource_resolver(bundle_resolver),\n"
                    "        }, &processor) != SXML_STATUS_OK) {\n"
                    "        sxml_bundle_resolver_destroy(bundle_resolver);\n"
                    "        sxml_bundle_destroy(bundle);\n"
                    "        return 4;\n"
                    "    }\n"
                    "    bool has_input = false;\n"
                    "    sxml_item input_doc = {0};\n"
                    "    if (input_path != NULL) {\n"
                    "        size_t input_size = 0U;\n"
                    "        uint8_t *input_bytes = app_read_file(input_path, &input_size);\n"
                    "        if (input_bytes == NULL) {\n"
                    "            fprintf(stderr, \"error: cannot read %s\\n\", input_path);\n"
                    "            sxml_processor_destroy(processor); sxml_bundle_resolver_destroy(bundle_resolver); sxml_bundle_destroy(bundle);\n"
                    "            return 3;\n"
                    "        }\n"
                    "        const sxml_status parse_status = sxml_processor_parse_document(\n"
                    "            processor, &(sxml_xml_parse_request){\n"
                    "                .input = {.bytes = input_bytes, .byte_count = input_size}},\n"
                    "            &input_doc);\n"
                    "        free(input_bytes);\n"
                    "        if (parse_status != SXML_STATUS_OK) {\n"
                    "            fprintf(stderr, \"error: input is not well-formed XML\\n\");\n"
                    "            sxml_processor_destroy(processor); sxml_bundle_resolver_destroy(bundle_resolver); sxml_bundle_destroy(bundle);\n"
                    "            return 1;\n"
                    "        }\n"
                    "        has_input = true;\n"
                    "    }\n"
                    "    const sxml_output_stream stdout_stream = {.state = NULL, .operations = &app_stdout_ops};\n"
                    "    sxml_error_record error_record = {0};\n"
                    "    int exit_code = 0;\n"));
        }
    }

    if (status == SXML_STATUS_OK) {
        switch (request->entrypoint_language) {
        case SXML_PROGRAM_LANGUAGE_XPATH:
            status = sxml_output_stream_write(
                sink,
                SXML_TEXT(
                    "    sxml_xpath_expression *expr = NULL;\n"
                    "    sxml_sequence result = {0};\n"
                    "    sxml_status run_status = sxml_xpath_expression_load(allocator,\n"
                    "        &(sxml_program_load_request){.processor = processor, .image_bytes = payload}, &expr);\n"
                    "    if (run_status == SXML_STATUS_OK) {\n"
                    "        run_status = sxml_xpath_expression_evaluate(expr, &(sxml_xpath_evaluation_request){\n"
                    "            .dynamic_context = {.has_context_value = has_input,\n"
                    "                                .context_value = has_input ? sxml_sequence_from_item(input_doc) : (sxml_sequence){0}},\n"
                    "            .error_record = &error_record}, &result);\n"
                    "    }\n"
                    "    if (run_status == SXML_STATUS_OK) {\n"
                    "        sxml_serialization_parameters sp = {0};\n"
                    "        sp.serialization_method = has_explicit_method ? method : SXML_SERIALIZATION_METHOD_ADAPTIVE;\n"
                    "        run_status = sxml_serialize_sequence(sxml_processor_get_item_heap(processor),\n"
                    "            &(sxml_serialization_request){.value = result, .serialization_parameters = sp, .error_record = &error_record},\n"
                    "            stdout_stream);\n"
                    "    }\n"
                    "    if (run_status != SXML_STATUS_OK) { exit_code = 1; }\n"
                    "    sxml_sequence_release(result);\n"
                    "    sxml_xpath_expression_destroy(expr);\n"));
            break;
        case SXML_PROGRAM_LANGUAGE_XQUERY:
            status = sxml_output_stream_write(
                sink,
                SXML_TEXT(
                    "    sxml_xquery_query *query = NULL;\n"
                    "    sxml_sequence result = {0};\n"
                    "    sxml_status run_status = sxml_xquery_query_load(allocator,\n"
                    "        &(sxml_program_load_request){.processor = processor, .image_bytes = payload}, &query);\n"
                    "    if (run_status == SXML_STATUS_OK) {\n"
                    "        run_status = sxml_xquery_query_evaluate(query, &(sxml_xquery_evaluation_request){\n"
                    "            .dynamic_context = {.has_context_value = has_input,\n"
                    "                                .context_value = has_input ? sxml_sequence_from_item(input_doc) : (sxml_sequence){0}},\n"
                    "            .error_record = &error_record}, &result);\n"
                    "    }\n"
                    "    if (run_status == SXML_STATUS_OK) {\n"
                    "        sxml_serialization_parameters sp = sxml_xquery_query_get_serialization_parameters(query);\n"
                    "        if (has_explicit_method) { sp.serialization_method = method; }\n"
                    "        run_status = sxml_serialize_sequence(sxml_processor_get_item_heap(processor),\n"
                    "            &(sxml_serialization_request){.value = result, .serialization_parameters = sp, .error_record = &error_record},\n"
                    "            stdout_stream);\n"
                    "    }\n"
                    "    if (run_status != SXML_STATUS_OK) { exit_code = 1; }\n"
                    "    sxml_sequence_release(result);\n"
                    "    sxml_xquery_query_destroy(query);\n"));
            break;
        case SXML_PROGRAM_LANGUAGE_XSLT:
            status = sxml_output_stream_write(
                sink,
                SXML_TEXT(
                    "    sxml_xslt_stylesheet *sheet = NULL;\n"
                    "    sxml_sequence result = {0};\n"
                    "    sxml_status run_status = sxml_xslt_stylesheet_load(allocator,\n"
                    "        &(sxml_program_load_request){.processor = processor, .image_bytes = payload}, &sheet);\n"
                    "    if (run_status == SXML_STATUS_OK) {\n"
                    "        run_status = sxml_xslt_stylesheet_transform(sheet, &(sxml_xslt_transformation_request){\n"
                    "            .has_initial_match_selection = has_input,\n"
                    "            .initial_match_selection = has_input ? sxml_sequence_from_item(input_doc) : (sxml_sequence){0},\n"
                    "            .error_record = &error_record}, &result);\n"
                    "    }\n"
                    "    if (run_status == SXML_STATUS_OK) {\n"
                    "        sxml_serialization_parameters sp = {0};\n"
                    "        sp.serialization_method = has_explicit_method ? method : SXML_SERIALIZATION_METHOD_XML;\n"
                    "        run_status = sxml_serialize_sequence(sxml_processor_get_item_heap(processor),\n"
                    "            &(sxml_serialization_request){.value = result, .serialization_parameters = sp, .error_record = &error_record},\n"
                    "            stdout_stream);\n"
                    "    }\n"
                    "    if (run_status != SXML_STATUS_OK) { exit_code = 1; }\n"
                    "    sxml_sequence_release(result);\n"
                    "    sxml_xslt_stylesheet_destroy(sheet);\n"));
            break;
        case SXML_PROGRAM_LANGUAGE_SCHEMATRON:
            status = sxml_output_stream_write(
                sink,
                SXML_TEXT(
                    "    (void)method; (void)has_explicit_method;\n"
                    "    sxml_schematron *schematron = NULL;\n"
                    "    sxml_schematron_outcome outcome = {0};\n"
                    "    sxml_status run_status = has_input ? sxml_schematron_load(allocator,\n"
                    "        &(sxml_program_load_request){.processor = processor, .image_bytes = payload}, &schematron)\n"
                    "        : SXML_STATUS_INVALID_ARGUMENT;\n"
                    "    if (run_status == SXML_STATUS_OK) {\n"
                    "        run_status = sxml_schematron_validate_node(schematron, &(sxml_schematron_validation_request){\n"
                    "            .node = input_doc, .svrl_output_stream = stdout_stream,\n"
                    "            .error_record = &error_record}, &outcome);\n"
                    "    }\n"
                    "    if (run_status != SXML_STATUS_OK || outcome.error_finding_count != 0U) { exit_code = 1; }\n"
                    "    sxml_schematron_destroy(schematron);\n"));
            break;
        case SXML_PROGRAM_LANGUAGE_NONE:
            return SXML_STATUS_INVALID_ARGUMENT;
        }
    }
    if (status == SXML_STATUS_OK) {
        status = sxml_output_stream_write(
            sink, SXML_TEXT("    if (has_input) { sxml_item_release(input_doc); }\n"
                            "    sxml_processor_destroy(processor);\n"
                            "    sxml_bundle_resolver_destroy(bundle_resolver);\n"
                            "    sxml_bundle_destroy(bundle);\n"
                            "    return exit_code;\n"
                            "}\n"));
    }
    return status;
}

typedef struct bundle_exe_compile_request {
    const sxml_cli_invocation *invocation;
    sxml_byte_view c_source_bytes;
    sxml_byte_view output_path;
    uint32_t embed_sxml;
} bundle_exe_compile_request;

static sxml_byte_view bundle_append_path(sxml_memory_view target, sxml_byte_view base,
                                         sxml_byte_view suffix) {
    if (base.byte_count + suffix.byte_count > target.byte_count) {
        return (sxml_byte_view){.bytes = NULL, .byte_count = 0U};
    }
    if (base.byte_count > 0U) {
        memcpy(target.bytes, base.bytes, base.byte_count);
    }
    if (suffix.byte_count > 0U) {
        memcpy(target.bytes + base.byte_count, suffix.bytes, suffix.byte_count);
    }
    return (sxml_byte_view){.bytes = target.bytes,
                            .byte_count = base.byte_count + suffix.byte_count};
}

static sxml_cli_exit_code bundle_compile_executable(const bundle_exe_compile_request *request) {
    const sxml_cli_invocation *invocation = request->invocation;
    if (invocation->process_runner.operations == NULL ||
        invocation->process_runner.operations->run_process == NULL ||
        invocation->file_writer.operations == NULL) {
        return bundle_report_error(invocation, SXML_TEXT("--format=exe"),
                                   SXML_TEXT("not supported on this platform"));
    }

    uint8_t sdk_storage[4096];
    sxml_byte_view sdk_dir = {0};
    if (!bundle_find_option(invocation, SXML_TEXT("sdk"), &sdk_dir)) {
        sxml_cli_environment_read env_read = {
            .name = SXML_TEXT("SXML_SDK"),
            .memory = {.bytes = sdk_storage, .byte_count = sizeof sdk_storage},
        };
        if (invocation->process_runner.operations->read_environment != NULL &&
            invocation->process_runner.operations->read_environment(
                invocation->process_runner.state, &env_read) == SXML_STATUS_OK &&
            env_read.value.byte_count > 0U) {
            sdk_dir = env_read.value;
        } else if (invocation->process_runner.operations->executable_directory != NULL) {
            uint8_t exe_dir_storage[4096];
            sxml_byte_view exe_dir = {0};
            invocation->process_runner.operations->executable_directory(
                invocation->process_runner.state,
                (sxml_memory_view){.bytes = exe_dir_storage, .byte_count = sizeof exe_dir_storage},
                &exe_dir);
            if (exe_dir.byte_count > 0U) {
                sdk_dir = bundle_append_path(
                    (sxml_memory_view){.bytes = sdk_storage, .byte_count = sizeof sdk_storage},
                    exe_dir, SXML_TEXT("/../sdk"));
            }
        }
    }
    if (sdk_dir.byte_count == 0U) {
        return bundle_report_error(invocation, SXML_TEXT("--sdk"),
                                   SXML_TEXT("cannot locate SXML SDK directory; pass --sdk=DIR"));
    }

    uint8_t compiler_storage[512];
    sxml_byte_view compiler = {0};
    if (!bundle_find_option(invocation, SXML_TEXT("cc"), &compiler)) {
        sxml_cli_environment_read cc_env = {
            .name = SXML_TEXT("CC"),
            .memory = {.bytes = compiler_storage, .byte_count = sizeof compiler_storage},
        };
        if (invocation->process_runner.operations->read_environment != NULL &&
            invocation->process_runner.operations->read_environment(
                invocation->process_runner.state, &cc_env) == SXML_STATUS_OK &&
            cc_env.value.byte_count > 0U) {
            compiler = cc_env.value;
        } else {
            compiler = SXML_TEXT("cc");
        }
    }

    uint8_t temp_path_storage[4096];
    const sxml_byte_view temp_c_path = bundle_append_path(
        (sxml_memory_view){.bytes = temp_path_storage, .byte_count = sizeof temp_path_storage},
        request->output_path, SXML_TEXT(".sxml_bundle.c"));
    if (temp_c_path.byte_count == 0U) {
        return SXML_CLI_EXIT_INTERNAL_ERROR;
    }

    sxml_cli_file_write temp_write = {0};
    if (invocation->file_writer.operations->begin(
            invocation->file_writer.state,
            &(sxml_cli_file_write_request){.allocator = invocation->allocator,
                                           .path = temp_c_path,
                                           .replaces_existing = true},
            &temp_write) != SXML_STATUS_OK) {
        return bundle_report_error(invocation, temp_c_path,
                                   SXML_TEXT("cannot write temporary C source"));
    }
    const sxml_status c_write_status = temp_write.stream.operations->write(
        temp_write.stream.state, request->c_source_bytes);
    if (c_write_status != SXML_STATUS_OK ||
        invocation->file_writer.operations->commit(invocation->file_writer.state, &temp_write) !=
            SXML_STATUS_OK) {
        invocation->file_writer.operations->abandon(invocation->file_writer.state, &temp_write);
        return bundle_report_error(invocation, temp_c_path,
                                   SXML_TEXT("cannot commit temporary C source"));
    }

    uint8_t include_flag_storage[4096];
    uint8_t include_flag_full[4096];
    uint8_t lib_path_storage[4096];
    uint8_t flags_path_storage[4096];
    const sxml_byte_view include_prefix = bundle_append_path(
        (sxml_memory_view){.bytes = include_flag_storage,
                           .byte_count = sizeof include_flag_storage},
        SXML_TEXT("-I"), sdk_dir);
    const sxml_byte_view include_flag = bundle_append_path(
        (sxml_memory_view){.bytes = include_flag_full, .byte_count = sizeof include_flag_full},
        include_prefix, SXML_TEXT("/include"));
    const sxml_byte_view lib_path = bundle_append_path(
        (sxml_memory_view){.bytes = lib_path_storage, .byte_count = sizeof lib_path_storage},
        sdk_dir,
        request->embed_sxml != 0U ? SXML_TEXT("/lib/libsxml_full.a")
                                  : SXML_TEXT("/lib/libsxml_vm.a"));
    const sxml_byte_view flags_path = bundle_append_path(
        (sxml_memory_view){.bytes = flags_path_storage, .byte_count = sizeof flags_path_storage},
        sdk_dir, SXML_TEXT("/sxml-sdk.flags"));

    sxml_byte_view sdk_flags_text = {0};
    if (flags_path.byte_count > 0U && invocation->file_reader.operations != NULL) {
        (void)sxml_cli_file_reader_read(
            invocation->file_reader,
            &(sxml_cli_file_read_request){.allocator = invocation->allocator, .path = flags_path},
            &sdk_flags_text);
    }

    sxml_byte_view argv_list[32];
    size_t argc_count = 0U;
    argv_list[argc_count++] = compiler;
    argv_list[argc_count++] = SXML_TEXT("-std=c17");
    argv_list[argc_count++] = SXML_TEXT("-O2");
#if defined(__APPLE__)
    argv_list[argc_count++] = SXML_TEXT("-Wl,-dead_strip");
#else
    argv_list[argc_count++] = SXML_TEXT("-Wl,--gc-sections");
#endif
    argv_list[argc_count++] = include_flag;
    argv_list[argc_count++] = temp_c_path;
    argv_list[argc_count++] = lib_path;
    size_t scan = 0U;
    while (scan < sdk_flags_text.byte_count && argc_count + 4U < 32U) {
        while (scan < sdk_flags_text.byte_count &&
               (sdk_flags_text.bytes[scan] == ' ' || sdk_flags_text.bytes[scan] == '\t' ||
                sdk_flags_text.bytes[scan] == '\n' || sdk_flags_text.bytes[scan] == '\r')) {
            scan += 1U;
        }
        const size_t start = scan;
        while (scan < sdk_flags_text.byte_count && sdk_flags_text.bytes[scan] != ' ' &&
               sdk_flags_text.bytes[scan] != '\t' && sdk_flags_text.bytes[scan] != '\n' &&
               sdk_flags_text.bytes[scan] != '\r') {
            scan += 1U;
        }
        if (scan > start) {
            argv_list[argc_count++] = (sxml_byte_view){.bytes = sdk_flags_text.bytes + start,
                                                       .byte_count = scan - start};
        }
    }
    argv_list[argc_count++] = SXML_TEXT("-lm");
#if !defined(__APPLE__) && !defined(_WIN32)
    if (request->embed_sxml != 0U) {
        argv_list[argc_count++] = SXML_TEXT("-ldl");
    }
#endif
    argv_list[argc_count++] = SXML_TEXT("-o");
    argv_list[argc_count++] = request->output_path;

    int compiler_exit = -1;
    const sxml_status spawn_status = invocation->process_runner.operations->run_process(
        invocation->process_runner.state,
        &(sxml_cli_process_request){.arguments = argv_list, .argument_count = argc_count},
        &compiler_exit);
    if (invocation->process_runner.operations->remove_file != NULL) {
        (void)invocation->process_runner.operations->remove_file(
            invocation->process_runner.state, temp_c_path);
    }
    sxml_allocator_release(invocation->allocator, (void *)sdk_flags_text.bytes);

    if (spawn_status != SXML_STATUS_OK || compiler_exit != 0) {
        return bundle_report_error(invocation, compiler,
                                   SXML_TEXT("C compiler failed while building executable"));
    }
    return SXML_CLI_EXIT_SUCCESS;
}

/* ----------------------------------------- Source discovery & fast.xml plan */

typedef struct bundle_source_item {
    sxml_byte_view uri;
    sxml_byte_view file_path;
    sxml_byte_view media_type;
    sxml_byte_view phase;
    sxml_bundle_entry_kind kind;
    sxml_bundle_entry_encoding encoding;
    uint32_t has_explicit_kind;
    uint32_t has_explicit_encoding;
} bundle_source_item;

typedef struct bundle_build_plan {
    sxml_allocator allocator;
    sxml_byte_view name;
    sxml_byte_view base_uri;
    sxml_byte_view entrypoint_uri;
    sxml_program_language entrypoint_language;
    uint32_t manifest_sets_uncompressed;
    uint32_t manifest_sets_exi;
    bundle_source_item *items;
    size_t item_count;
    size_t item_capacity;
} bundle_build_plan;

static sxml_status bundle_copy_bytes(sxml_allocator allocator, sxml_byte_view source,
                                     sxml_byte_view *out_copy) {
    *out_copy = (sxml_byte_view){.bytes = NULL, .byte_count = 0U};
    if (source.byte_count == 0U) {
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate(
        allocator, (sxml_allocation_request){.byte_count = source.byte_count, .alignment = 1U},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    memcpy(memory, source.bytes, source.byte_count);
    *out_copy = (sxml_byte_view){.bytes = memory, .byte_count = source.byte_count};
    return SXML_STATUS_OK;
}

typedef struct bundle_join_request {
    sxml_allocator allocator;
    sxml_byte_view left;
    sxml_byte_view separator;
    sxml_byte_view right;
} bundle_join_request;

static sxml_status bundle_join_views(const bundle_join_request *request, sxml_byte_view *out_view) {
    const size_t total =
        request->left.byte_count + request->separator.byte_count + request->right.byte_count;
    *out_view = (sxml_byte_view){.bytes = NULL, .byte_count = 0U};
    if (total == 0U) {
        return SXML_STATUS_OK;
    }
    void *memory = NULL;
    const sxml_status status = sxml_allocator_allocate(
        request->allocator, (sxml_allocation_request){.byte_count = total, .alignment = 1U},
        &memory);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    uint8_t *cursor = memory;
    if (request->left.byte_count > 0U) {
        memcpy(cursor, request->left.bytes, request->left.byte_count);
        cursor += request->left.byte_count;
    }
    if (request->separator.byte_count > 0U) {
        memcpy(cursor, request->separator.bytes, request->separator.byte_count);
        cursor += request->separator.byte_count;
    }
    if (request->right.byte_count > 0U) {
        memcpy(cursor, request->right.bytes, request->right.byte_count);
    }
    *out_view = (sxml_byte_view){.bytes = memory, .byte_count = total};
    return SXML_STATUS_OK;
}

static sxml_byte_view bundle_trim_trailing_slashes(sxml_byte_view path) {
    size_t count = path.byte_count;
    while (count > 1U && (path.bytes[count - 1U] == '/' || path.bytes[count - 1U] == '\\')) {
        count -= 1U;
    }
    return (sxml_byte_view){.bytes = path.bytes, .byte_count = count};
}

static sxml_byte_view bundle_path_basename(sxml_byte_view path) {
    const sxml_byte_view trimmed = bundle_trim_trailing_slashes(path);
    size_t last_separator = trimmed.byte_count;
    for (size_t index = trimmed.byte_count; index > 0U; index -= 1U) {
        const uint8_t byte_value = trimmed.bytes[index - 1U];
        if (byte_value == '/' || byte_value == '\\') {
            last_separator = index - 1U;
            break;
        }
    }
    if (last_separator == trimmed.byte_count) {
        return trimmed;
    }
    return (sxml_byte_view){.bytes = trimmed.bytes + last_separator + 1U,
                            .byte_count = trimmed.byte_count - last_separator - 1U};
}

static sxml_byte_view bundle_path_parent(sxml_byte_view path) {
    const sxml_byte_view trimmed = bundle_trim_trailing_slashes(path);
    for (size_t index = trimmed.byte_count; index > 0U; index -= 1U) {
        const uint8_t byte_value = trimmed.bytes[index - 1U];
        if (byte_value == '/' || byte_value == '\\') {
            if (index == 1U) {
                return (sxml_byte_view){.bytes = trimmed.bytes, .byte_count = 1U};
            }
            return (sxml_byte_view){.bytes = trimmed.bytes, .byte_count = index - 1U};
        }
    }
    return SXML_TEXT("");
}

static sxml_byte_view bundle_path_stem(sxml_byte_view file_name) {
    const sxml_byte_view base = bundle_path_basename(file_name);
    for (size_t index = base.byte_count; index > 0U; index -= 1U) {
        if (base.bytes[index - 1U] == '.') {
            if (index == 1U) {
                return base;
            }
            return (sxml_byte_view){.bytes = base.bytes, .byte_count = index - 1U};
        }
    }
    return base;
}

static bool bundle_path_is_absolute(sxml_byte_view path) {
    if (path.byte_count >= 1U && (path.bytes[0] == '/' || path.bytes[0] == '\\')) {
        return true;
    }
    if (path.byte_count >= 3U && path.bytes[1] == ':' &&
        (path.bytes[2] == '/' || path.bytes[2] == '\\')) {
        return true;
    }
    return false;
}

static void bundle_release_source_item(sxml_allocator allocator, bundle_source_item *item) {
    sxml_allocator_release(allocator, (void *)item->uri.bytes);
    sxml_allocator_release(allocator, (void *)item->file_path.bytes);
    sxml_allocator_release(allocator, (void *)item->media_type.bytes);
    sxml_allocator_release(allocator, (void *)item->phase.bytes);
    memset(item, 0, sizeof *item);
}

static void bundle_release_plan(bundle_build_plan *plan) {
    const sxml_allocator allocator = plan->allocator;
    sxml_allocator_release(allocator, (void *)plan->name.bytes);
    sxml_allocator_release(allocator, (void *)plan->base_uri.bytes);
    sxml_allocator_release(allocator, (void *)plan->entrypoint_uri.bytes);
    for (size_t index = 0U; index < plan->item_count; index += 1U) {
        bundle_release_source_item(allocator, &plan->items[index]);
    }
    sxml_allocator_release(allocator, plan->items);
    memset(plan, 0, sizeof *plan);
}

static sxml_status bundle_plan_append_item(bundle_build_plan *plan, const bundle_source_item *item) {
    if (plan->item_count == plan->item_capacity) {
        const size_t next_capacity = plan->item_capacity == 0U ? 16U : plan->item_capacity * 2U;
        void *memory = NULL;
        const sxml_status status = sxml_allocator_allocate(
            plan->allocator,
            (sxml_allocation_request){.byte_count = next_capacity * sizeof(bundle_source_item),
                                      .alignment = alignof(bundle_source_item)},
            &memory);
        if (status != SXML_STATUS_OK) {
            return status;
        }
        if (plan->item_count > 0U) {
            memcpy(memory, plan->items, plan->item_count * sizeof(bundle_source_item));
        }
        sxml_allocator_release(plan->allocator, plan->items);
        plan->items = memory;
        plan->item_capacity = next_capacity;
    }
    plan->items[plan->item_count] = *item;
    plan->item_count += 1U;
    return SXML_STATUS_OK;
}

static int bundle_compare_views(sxml_byte_view left, sxml_byte_view right) {
    const size_t min_count = left.byte_count < right.byte_count ? left.byte_count : right.byte_count;
    if (min_count > 0U) {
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

static void bundle_sort_plan_items(bundle_build_plan *plan) {
    for (size_t outer = 1U; outer < plan->item_count; outer += 1U) {
        const bundle_source_item key = plan->items[outer];
        size_t inner = outer;
        while (inner > 0U && bundle_compare_views(plan->items[inner - 1U].uri, key.uri) > 0) {
            plan->items[inner] = plan->items[inner - 1U];
            inner -= 1U;
        }
        plan->items[inner] = key;
    }
}

/* ------------------------------------------- Source manifest (fast.xml) */

typedef enum bundle_source_manifest_element {
    SXML_BUNDLE_MANIFEST_ELEMENT_OTHER = 0,
    SXML_BUNDLE_MANIFEST_ELEMENT_BUNDLE = 1,
    SXML_BUNDLE_MANIFEST_ELEMENT_ENTRYPOINT = 2,
    SXML_BUNDLE_MANIFEST_ELEMENT_ENTRY = 3,
} bundle_source_manifest_element;

typedef struct bundle_source_manifest_state {
    bundle_build_plan *plan;
    sxml_name_pool *name_pool;
    sxml_byte_view base_directory;
    size_t depth;
    bundle_source_manifest_element current_element;
    uint32_t saw_root;
    uint32_t has_pending;
    size_t pending_depth;
    sxml_byte_view pending_source;
    sxml_byte_view pending_path;
    bundle_source_item pending;
} bundle_source_manifest_state;

static sxml_status source_manifest_start_document(void *raw_state,
                                                  const sxml_document_start_event *event) {
    (void)raw_state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status source_manifest_end_document(void *raw_state) {
    (void)raw_state;
    return SXML_STATUS_OK;
}

static sxml_status source_manifest_noop_namespace(void *raw_state,
                                                  const sxml_namespace_binding *binding) {
    (void)raw_state;
    (void)binding;
    return SXML_STATUS_OK;
}

static sxml_status source_manifest_noop_text(void *raw_state, const sxml_text_event *event) {
    (void)raw_state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status source_manifest_noop_comment(void *raw_state, const sxml_comment_event *event) {
    (void)raw_state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status source_manifest_noop_pi(void *raw_state,
                                           const sxml_processing_instruction_event *event) {
    (void)raw_state;
    (void)event;
    return SXML_STATUS_OK;
}

static sxml_status source_manifest_noop_entity(void *raw_state,
                                               const sxml_unparsed_entity *entity) {
    (void)raw_state;
    (void)entity;
    return SXML_STATUS_OK;
}

static void source_manifest_clear_pending(bundle_source_manifest_state *state) {
    const sxml_allocator allocator = state->plan->allocator;
    sxml_allocator_release(allocator, (void *)state->pending_source.bytes);
    sxml_allocator_release(allocator, (void *)state->pending_path.bytes);
    state->pending_source = (sxml_byte_view){.bytes = NULL, .byte_count = 0U};
    state->pending_path = (sxml_byte_view){.bytes = NULL, .byte_count = 0U};
    bundle_release_source_item(allocator, &state->pending);
    state->has_pending = 0U;
}

static sxml_status source_manifest_start_element(void *raw_state,
                                                 const sxml_element_start_event *event) {
    bundle_source_manifest_state *state = raw_state;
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
    state->current_element = SXML_BUNDLE_MANIFEST_ELEMENT_OTHER;
    const bool in_namespace =
        namespace_uri.byte_count == 0U ||
        bundle_views_equal(namespace_uri, SXML_TEXT("urn:sxml:fast:1"));
    if (!in_namespace) {
        return SXML_STATUS_OK;
    }
    if (state->depth == 1U && bundle_views_equal(parts.local_name, SXML_TEXT("bundle"))) {
        state->saw_root = 1U;
        state->current_element = SXML_BUNDLE_MANIFEST_ELEMENT_BUNDLE;
    } else if (state->depth == 2U &&
               bundle_views_equal(parts.local_name, SXML_TEXT("entrypoint"))) {
        state->current_element = SXML_BUNDLE_MANIFEST_ELEMENT_ENTRYPOINT;
    } else if ((state->depth == 2U || state->depth == 3U) &&
               bundle_views_equal(parts.local_name, SXML_TEXT("entry"))) {
        state->current_element = SXML_BUNDLE_MANIFEST_ELEMENT_ENTRY;
        state->has_pending = 1U;
        state->pending_depth = state->depth;
        memset(&state->pending, 0, sizeof state->pending);
        state->pending_source = (sxml_byte_view){.bytes = NULL, .byte_count = 0U};
        state->pending_path = (sxml_byte_view){.bytes = NULL, .byte_count = 0U};
    }
    return SXML_STATUS_OK;
}

static sxml_status source_manifest_add_attribute(void *raw_state,
                                                 const sxml_attribute_event *event) {
    bundle_source_manifest_state *state = raw_state;
    const sxml_allocator allocator = state->plan->allocator;
    sxml_name_parts parts = {0};
    const sxml_status status =
        sxml_name_pool_get_name_parts(state->name_pool, event->attribute_name, &parts);
    if (status != SXML_STATUS_OK) {
        return status;
    }
    if (parts.namespace_uri.index != 0U) {
        return SXML_STATUS_OK;
    }
    const sxml_byte_view value = event->attribute_value;
    switch (state->current_element) {
    case SXML_BUNDLE_MANIFEST_ELEMENT_BUNDLE:
        if (bundle_views_equal(parts.local_name, SXML_TEXT("name"))) {
            sxml_allocator_release(allocator, (void *)state->plan->name.bytes);
            return bundle_copy_bytes(allocator, value, &state->plan->name);
        }
        if (bundle_views_equal(parts.local_name, SXML_TEXT("base-uri"))) {
            sxml_allocator_release(allocator, (void *)state->plan->base_uri.bytes);
            return bundle_copy_bytes(allocator, value, &state->plan->base_uri);
        }
        if (bundle_views_equal(parts.local_name, SXML_TEXT("compression"))) {
            if (bundle_views_equal(value, SXML_TEXT("none")) ||
                bundle_views_equal(value, SXML_TEXT("uncompressed"))) {
                state->plan->manifest_sets_uncompressed = 1U;
            }
        } else if (bundle_views_equal(parts.local_name, SXML_TEXT("exi"))) {
            if (bundle_views_equal(value, SXML_TEXT("true")) ||
                bundle_views_equal(value, SXML_TEXT("yes")) ||
                bundle_views_equal(value, SXML_TEXT("1"))) {
                state->plan->manifest_sets_exi = 1U;
            }
        }
        return SXML_STATUS_OK;
    case SXML_BUNDLE_MANIFEST_ELEMENT_ENTRYPOINT:
        if (bundle_views_equal(parts.local_name, SXML_TEXT("uri"))) {
            sxml_allocator_release(allocator, (void *)state->plan->entrypoint_uri.bytes);
            return bundle_copy_bytes(allocator, value, &state->plan->entrypoint_uri);
        }
        if (bundle_views_equal(parts.local_name, SXML_TEXT("language"))) {
            state->plan->entrypoint_language = bundle_parse_language(value);
        }
        return SXML_STATUS_OK;
    case SXML_BUNDLE_MANIFEST_ELEMENT_ENTRY:
        if (bundle_views_equal(parts.local_name, SXML_TEXT("source"))) {
            sxml_allocator_release(allocator, (void *)state->pending_source.bytes);
            return bundle_copy_bytes(allocator, value, &state->pending_source);
        }
        if (bundle_views_equal(parts.local_name, SXML_TEXT("path"))) {
            sxml_allocator_release(allocator, (void *)state->pending_path.bytes);
            return bundle_copy_bytes(allocator, value, &state->pending_path);
        }
        if (bundle_views_equal(parts.local_name, SXML_TEXT("uri"))) {
            sxml_allocator_release(allocator, (void *)state->pending.uri.bytes);
            return bundle_copy_bytes(allocator, value, &state->pending.uri);
        }
        if (bundle_views_equal(parts.local_name, SXML_TEXT("kind"))) {
            state->pending.kind = bundle_parse_kind(value);
            state->pending.has_explicit_kind = 1U;
        } else if (bundle_views_equal(parts.local_name, SXML_TEXT("encoding"))) {
            state->pending.encoding = bundle_parse_encoding(value);
            state->pending.has_explicit_encoding = 1U;
        } else if (bundle_views_equal(parts.local_name, SXML_TEXT("media-type"))) {
            sxml_allocator_release(allocator, (void *)state->pending.media_type.bytes);
            return bundle_copy_bytes(allocator, value, &state->pending.media_type);
        } else if (bundle_views_equal(parts.local_name, SXML_TEXT("phase"))) {
            sxml_allocator_release(allocator, (void *)state->pending.phase.bytes);
            return bundle_copy_bytes(allocator, value, &state->pending.phase);
        }
        return SXML_STATUS_OK;
    case SXML_BUNDLE_MANIFEST_ELEMENT_OTHER:
        return SXML_STATUS_OK;
    }
    return SXML_STATUS_OK;
}

static sxml_status source_manifest_end_element(void *raw_state) {
    bundle_source_manifest_state *state = raw_state;
    const sxml_allocator allocator = state->plan->allocator;
    if (state->has_pending != 0U && state->depth == state->pending_depth) {
        state->has_pending = 0U;
        sxml_byte_view source_rel = state->pending_source;
        if (source_rel.byte_count == 0U) {
            source_rel = state->pending.uri.byte_count > 0U ? state->pending.uri
                                                            : state->pending_path;
        }
        if (state->pending.uri.byte_count == 0U) {
            const sxml_byte_view fallback_uri =
                source_rel.byte_count > 0U ? source_rel : state->pending_path;
            if (bundle_copy_bytes(allocator, fallback_uri, &state->pending.uri) != SXML_STATUS_OK) {
                source_manifest_clear_pending(state);
                return SXML_STATUS_OUT_OF_MEMORY;
            }
        }
        if (source_rel.byte_count == 0U || state->pending.uri.byte_count == 0U) {
            source_manifest_clear_pending(state);
            return SXML_STATUS_MALFORMED_INPUT;
        }
        sxml_status path_status = SXML_STATUS_OK;
        if (bundle_path_is_absolute(source_rel) || state->base_directory.byte_count == 0U) {
            path_status = bundle_copy_bytes(allocator, source_rel, &state->pending.file_path);
        } else {
            path_status = bundle_join_views(
                &(bundle_join_request){.allocator = allocator,
                                       .left = bundle_trim_trailing_slashes(state->base_directory),
                                       .separator = SXML_TEXT("/"),
                                       .right = source_rel},
                &state->pending.file_path);
        }
        sxml_allocator_release(allocator, (void *)state->pending_source.bytes);
        sxml_allocator_release(allocator, (void *)state->pending_path.bytes);
        state->pending_source = (sxml_byte_view){.bytes = NULL, .byte_count = 0U};
        state->pending_path = (sxml_byte_view){.bytes = NULL, .byte_count = 0U};
        if (path_status != SXML_STATUS_OK) {
            bundle_release_source_item(allocator, &state->pending);
            return path_status;
        }
        const sxml_status append_status = bundle_plan_append_item(state->plan, &state->pending);
        if (append_status != SXML_STATUS_OK) {
            bundle_release_source_item(allocator, &state->pending);
            return append_status;
        }
        memset(&state->pending, 0, sizeof state->pending);
    }
    if (state->depth > 0U) {
        state->depth -= 1U;
    }
    state->current_element = SXML_BUNDLE_MANIFEST_ELEMENT_OTHER;
    return SXML_STATUS_OK;
}

static const sxml_tree_builder_operations source_manifest_builder_operations = {
    .start_document = source_manifest_start_document,
    .end_document = source_manifest_end_document,
    .start_element = source_manifest_start_element,
    .add_namespace_binding = source_manifest_noop_namespace,
    .add_attribute = source_manifest_add_attribute,
    .end_element = source_manifest_end_element,
    .add_text = source_manifest_noop_text,
    .add_comment = source_manifest_noop_comment,
    .add_processing_instruction = source_manifest_noop_pi,
    .add_unparsed_entity = source_manifest_noop_entity,
    .set_element_identity = NULL,
};

typedef struct bundle_manifest_load_request {
    const sxml_cli_invocation *invocation;
    sxml_byte_view manifest_path;
    sxml_byte_view base_directory;
} bundle_manifest_load_request;

static sxml_cli_exit_code bundle_load_manifest_plan(const bundle_manifest_load_request *request,
                                                    bundle_build_plan *plan) {
    const sxml_allocator allocator = request->invocation->allocator;
    sxml_byte_view manifest_bytes = {0};
    if (sxml_cli_file_reader_read(
            request->invocation->file_reader,
            &(sxml_cli_file_read_request){.allocator = allocator, .path = request->manifest_path},
            &manifest_bytes) != SXML_STATUS_OK) {
        return bundle_report_error(request->invocation, request->manifest_path,
                                   SXML_TEXT("cannot read"));
    }
    sxml_name_pool *name_pool = NULL;
    sxml_status status = sxml_name_pool_create(
        allocator, &(sxml_name_pool_configuration){.allocator = allocator}, &name_pool);
    sxml_xml_parser *parser = NULL;
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_parser_create(
            allocator,
            &(sxml_xml_parser_configuration){.allocator = allocator, .name_pool = name_pool},
            &parser);
    }
    bundle_source_manifest_state parser_state = {
        .plan = plan,
        .name_pool = name_pool,
        .base_directory = request->base_directory,
        .depth = 0U,
    };
    if (status == SXML_STATUS_OK) {
        status = sxml_xml_parser_parse(
            parser,
            &(sxml_xml_parse_request){.input = manifest_bytes,
                                      .source_name = request->manifest_path},
            (sxml_tree_builder){.state = &parser_state,
                                .operations = &source_manifest_builder_operations});
    }
    if (parser_state.has_pending != 0U) {
        source_manifest_clear_pending(&parser_state);
    }
    sxml_xml_parser_destroy(parser);
    sxml_name_pool_destroy(name_pool);
    sxml_allocator_release(allocator, (void *)manifest_bytes.bytes);
    if (status != SXML_STATUS_OK || parser_state.saw_root == 0U) {
        return bundle_report_error(request->invocation, request->manifest_path,
                                   SXML_TEXT("invalid fast.xml manifest"));
    }
    return SXML_CLI_EXIT_SUCCESS;
}

/* ------------------------------------------- Recursive directory scanning */

typedef struct bundle_directory_scan_state {
    const sxml_cli_invocation *invocation;
    bundle_build_plan *plan;
    sxml_byte_view directory_path;
    sxml_byte_view relative_prefix;
    size_t depth;
} bundle_directory_scan_state;

static sxml_status bundle_scan_directory_recursive(const bundle_directory_scan_state *context);

static sxml_status bundle_directory_entry_callback(void *raw_state, const sxml_file_entry *entry) {
    const bundle_directory_scan_state *context = raw_state;
    const sxml_allocator allocator = context->plan->allocator;
    if (entry->name.byte_count == 0U || entry->name.bytes[0] == '.') {
        return SXML_STATUS_OK;
    }
    if (entry->file_kind == SXML_FILE_KIND_FILE &&
        (bundle_ends_with_ci(entry->name, SXML_TEXT(".fast")) ||
         bundle_views_equal(entry->name, SXML_TEXT("fast.xml")))) {
        return SXML_STATUS_OK;
    }

    sxml_byte_view child_path = {0};
    sxml_status status = bundle_join_views(
        &(bundle_join_request){.allocator = allocator,
                               .left = bundle_trim_trailing_slashes(context->directory_path),
                               .separator = SXML_TEXT("/"),
                               .right = entry->name},
        &child_path);
    if (status != SXML_STATUS_OK) {
        return status;
    }

    sxml_byte_view child_relative = {0};
    if (context->relative_prefix.byte_count == 0U) {
        status = bundle_copy_bytes(allocator, entry->name, &child_relative);
    } else {
        status = bundle_join_views(
            &(bundle_join_request){.allocator = allocator,
                                   .left = context->relative_prefix,
                                   .separator = SXML_TEXT("/"),
                                   .right = entry->name},
            &child_relative);
    }
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(allocator, (void *)child_path.bytes);
        return status;
    }

    if (entry->file_kind == SXML_FILE_KIND_DIRECTORY) {
        if (context->depth < 32U) {
            const bundle_directory_scan_state nested = {
                .invocation = context->invocation,
                .plan = context->plan,
                .directory_path = child_path,
                .relative_prefix = child_relative,
                .depth = context->depth + 1U,
            };
            status = bundle_scan_directory_recursive(&nested);
        }
        sxml_allocator_release(allocator, (void *)child_path.bytes);
        sxml_allocator_release(allocator, (void *)child_relative.bytes);
        return status;
    }

    if (entry->file_kind != SXML_FILE_KIND_FILE) {
        sxml_allocator_release(allocator, (void *)child_path.bytes);
        sxml_allocator_release(allocator, (void *)child_relative.bytes);
        return SXML_STATUS_OK;
    }

    const bundle_source_item item = {
        .uri = child_relative,
        .file_path = child_path,
        .kind = bundle_infer_kind(child_relative),
    };
    status = bundle_plan_append_item(context->plan, &item);
    if (status != SXML_STATUS_OK) {
        sxml_allocator_release(allocator, (void *)child_path.bytes);
        sxml_allocator_release(allocator, (void *)child_relative.bytes);
    }
    return status;
}

static sxml_status bundle_scan_directory_recursive(const bundle_directory_scan_state *context) {
    const sxml_file_system file_system = context->invocation->file_system;
    if (file_system.operations == NULL || file_system.operations->list == NULL) {
        return SXML_STATUS_UNSUPPORTED_FEATURE;
    }
    return file_system.operations->list(
        file_system.state,
        &(sxml_file_list_request){
            .path = context->directory_path,
            .sink = {.state = (void *)context, .add = bundle_directory_entry_callback}});
}

static sxml_byte_view bundle_derive_directory_name(const sxml_cli_invocation *invocation,
                                                   sxml_byte_view directory_path) {
    const sxml_byte_view base = bundle_path_basename(directory_path);
    if (base.byte_count > 0U && !bundle_views_equal(base, SXML_TEXT(".")) &&
        !bundle_views_equal(base, SXML_TEXT("..")) && !bundle_views_equal(base, SXML_TEXT("/"))) {
        return base;
    }
    if (invocation->working_directory.byte_count > 0U) {
        const sxml_byte_view cwd_base = bundle_path_basename(invocation->working_directory);
        if (cwd_base.byte_count > 0U && !bundle_views_equal(cwd_base, SXML_TEXT("/"))) {
            return cwd_base;
        }
    }
    return SXML_TEXT("app");
}

static bool bundle_is_top_level_named(sxml_byte_view uri, sxml_byte_view stem_name) {
    if (memchr(uri.bytes, '/', uri.byte_count) != NULL) {
        return false;
    }
    return bundle_views_equal(bundle_path_stem(uri), stem_name);
}

typedef struct bundle_entrypoint_choice {
    sxml_byte_view uri;
    sxml_program_language language;
    size_t match_count;
} bundle_entrypoint_choice;

static void bundle_derive_entrypoint(const prepared_bundle_entry *entries, size_t count,
                                     bundle_entrypoint_choice *choice) {
    *choice = (bundle_entrypoint_choice){0};

    /* 1. Top-level main.<prog-ext> */
    size_t main_count = 0U;
    size_t main_index = 0U;
    for (size_t index = 0U; index < count; index += 1U) {
        if (bundle_language_for_kind(entries[index].write_entry.kind) !=
                SXML_PROGRAM_LANGUAGE_NONE &&
            bundle_is_top_level_named(entries[index].write_entry.uri, SXML_TEXT("main"))) {
            main_index = index;
            main_count += 1U;
        }
    }
    if (main_count == 1U) {
        choice->uri = entries[main_index].write_entry.uri;
        choice->language = bundle_language_for_kind(entries[main_index].write_entry.kind);
        choice->match_count = 1U;
        return;
    }
    if (main_count > 1U) {
        choice->match_count = main_count;
        return;
    }

    /* 2. Top-level index.<prog-ext> */
    size_t index_count = 0U;
    size_t index_entry = 0U;
    for (size_t index = 0U; index < count; index += 1U) {
        if (bundle_language_for_kind(entries[index].write_entry.kind) !=
                SXML_PROGRAM_LANGUAGE_NONE &&
            bundle_is_top_level_named(entries[index].write_entry.uri, SXML_TEXT("index"))) {
            index_entry = index;
            index_count += 1U;
        }
    }
    if (index_count == 1U) {
        choice->uri = entries[index_entry].write_entry.uri;
        choice->language = bundle_language_for_kind(entries[index_entry].write_entry.kind);
        choice->match_count = 1U;
        return;
    }
    if (index_count > 1U) {
        choice->match_count = index_count;
        return;
    }

    /* 3. Exactly one runnable program anywhere in the bundle. */
    size_t runnable_count = 0U;
    size_t runnable_index = 0U;
    for (size_t index = 0U; index < count; index += 1U) {
        if (bundle_language_for_kind(entries[index].write_entry.kind) !=
            SXML_PROGRAM_LANGUAGE_NONE) {
            runnable_index = index;
            runnable_count += 1U;
        }
    }
    if (runnable_count == 1U) {
        choice->uri = entries[runnable_index].write_entry.uri;
        choice->language = bundle_language_for_kind(entries[runnable_index].write_entry.kind);
        choice->match_count = 1U;
        return;
    }
    choice->match_count = runnable_count;
}

static sxml_cli_exit_code run_bundle_build(const sxml_cli_invocation *invocation) {
    const sxml_allocator allocator = invocation->allocator;
    const bool make_executable = sxml_query_has_option(invocation, SXML_TEXT("executable"));
    const bool embed_sxml = sxml_query_has_option(invocation, SXML_TEXT("embed-sxml"));
    sxml_byte_view format = SXML_TEXT("fast");
    sxml_byte_view format_option = {0};
    const bool has_format = bundle_find_option(invocation, SXML_TEXT("format"), &format_option);
    if (has_format) {
        format = format_option;
    }
    const bool format_is_fast = bundle_views_equal(format, SXML_TEXT("fast"));
    const bool format_is_c = bundle_views_equal(format, SXML_TEXT("c"));
    const bool format_is_c_app = bundle_views_equal(format, SXML_TEXT("c-app"));
    const bool format_is_exe = bundle_views_equal(format, SXML_TEXT("exe"));
    if (!format_is_fast && !format_is_c && !format_is_c_app && !format_is_exe) {
        return sxml_cli_invocation_report_usage_error(
            invocation, SXML_TEXT("build supports --format=fast, c, c-app or exe"));
    }

    const size_t positional_count = sxml_cli_arguments_positional_count(invocation->arguments);
    if (positional_count > 1U) {
        return sxml_cli_invocation_report_usage_error(
            invocation, SXML_TEXT("give at most one SOURCE (directory, fast.xml, or file)"));
    }

    bundle_build_plan plan = {.allocator = allocator};
    bool has_source_positional = false;
    if (positional_count == 1U) {
        has_source_positional = true;
        sxml_byte_view source_path = {0};
        (void)sxml_cli_arguments_get_positional(invocation->arguments, 0U, &source_path);
        sxml_file_description description = {.file_kind = SXML_FILE_KIND_NONE};
        if (invocation->file_system.operations != NULL &&
            invocation->file_system.operations->describe != NULL) {
            (void)invocation->file_system.operations->describe(
                invocation->file_system.state, source_path, &description);
        } else if (invocation->file_writer.operations != NULL &&
                   invocation->file_writer.operations->find_kind != NULL) {
            sxml_cli_file_kind kind = SXML_CLI_FILE_KIND_NONE;
            if (invocation->file_writer.operations->find_kind(invocation->file_writer.state,
                                                              source_path, &kind) ==
                SXML_STATUS_OK) {
                if (kind == SXML_CLI_FILE_KIND_DIRECTORY) {
                    description.file_kind = SXML_FILE_KIND_DIRECTORY;
                } else if (kind == SXML_CLI_FILE_KIND_FILE) {
                    description.file_kind = SXML_FILE_KIND_FILE;
                }
            }
        }
        if (description.file_kind == SXML_FILE_KIND_DIRECTORY) {
            const sxml_byte_view derived_name =
                bundle_derive_directory_name(invocation, source_path);
            sxml_byte_view manifest_candidate = {0};
            if (bundle_join_views(
                    &(bundle_join_request){.allocator = allocator,
                                           .left = bundle_trim_trailing_slashes(source_path),
                                           .separator = SXML_TEXT("/"),
                                           .right = SXML_TEXT("fast.xml")},
                    &manifest_candidate) != SXML_STATUS_OK) {
                bundle_release_plan(&plan);
                return SXML_CLI_EXIT_INTERNAL_ERROR;
            }
            sxml_file_description manifest_description = {.file_kind = SXML_FILE_KIND_NONE};
            if (invocation->file_system.operations != NULL &&
                invocation->file_system.operations->describe != NULL) {
                (void)invocation->file_system.operations->describe(
                    invocation->file_system.state, manifest_candidate, &manifest_description);
            }
            if (manifest_description.file_kind == SXML_FILE_KIND_FILE) {
                const sxml_cli_exit_code manifest_exit = bundle_load_manifest_plan(
                    &(bundle_manifest_load_request){.invocation = invocation,
                                                    .manifest_path = manifest_candidate,
                                                    .base_directory = source_path},
                    &plan);
                sxml_allocator_release(allocator, (void *)manifest_candidate.bytes);
                if (manifest_exit != SXML_CLI_EXIT_SUCCESS) {
                    bundle_release_plan(&plan);
                    return manifest_exit;
                }
            } else {
                sxml_allocator_release(allocator, (void *)manifest_candidate.bytes);
                const bundle_directory_scan_state scan_state = {
                    .invocation = invocation,
                    .plan = &plan,
                    .directory_path = source_path,
                    .relative_prefix = SXML_TEXT(""),
                    .depth = 0U,
                };
                if (bundle_scan_directory_recursive(&scan_state) != SXML_STATUS_OK) {
                    bundle_release_plan(&plan);
                    return bundle_report_error(invocation, source_path,
                                               SXML_TEXT("cannot read directory"));
                }
                bundle_sort_plan_items(&plan);
            }
            if (plan.name.byte_count == 0U &&
                bundle_copy_bytes(allocator, derived_name, &plan.name) != SXML_STATUS_OK) {
                bundle_release_plan(&plan);
                return SXML_CLI_EXIT_INTERNAL_ERROR;
            }
        } else if (description.file_kind == SXML_FILE_KIND_FILE) {
            const sxml_byte_view base_name = bundle_path_basename(source_path);
            if (bundle_views_equal(base_name, SXML_TEXT("fast.xml"))) {
                const sxml_byte_view parent = bundle_path_parent(source_path);
                const sxml_cli_exit_code manifest_exit = bundle_load_manifest_plan(
                    &(bundle_manifest_load_request){.invocation = invocation,
                                                    .manifest_path = source_path,
                                                    .base_directory = parent},
                    &plan);
                if (manifest_exit != SXML_CLI_EXIT_SUCCESS) {
                    bundle_release_plan(&plan);
                    return manifest_exit;
                }
                if (plan.name.byte_count == 0U) {
                    const sxml_byte_view fallback_name =
                        parent.byte_count > 0U ? bundle_derive_directory_name(invocation, parent)
                                               : bundle_derive_directory_name(invocation, SXML_TEXT("."));
                    if (bundle_copy_bytes(allocator, fallback_name, &plan.name) != SXML_STATUS_OK) {
                        bundle_release_plan(&plan);
                        return SXML_CLI_EXIT_INTERNAL_ERROR;
                    }
                }
            } else {
                const sxml_byte_view stem = bundle_path_stem(base_name);
                bundle_source_item single = {0};
                if (bundle_copy_bytes(allocator, stem, &plan.name) != SXML_STATUS_OK ||
                    bundle_copy_bytes(allocator, base_name, &single.uri) != SXML_STATUS_OK ||
                    bundle_copy_bytes(allocator, source_path, &single.file_path) !=
                        SXML_STATUS_OK) {
                    bundle_release_source_item(allocator, &single);
                    bundle_release_plan(&plan);
                    return SXML_CLI_EXIT_INTERNAL_ERROR;
                }
                single.kind = bundle_infer_kind(base_name);
                if (bundle_plan_append_item(&plan, &single) != SXML_STATUS_OK) {
                    bundle_release_source_item(allocator, &single);
                    bundle_release_plan(&plan);
                    return SXML_CLI_EXIT_INTERNAL_ERROR;
                }
            }
        } else {
            bundle_release_plan(&plan);
            return bundle_report_error(invocation, source_path, SXML_TEXT("cannot read"));
        }
    }

    /* Append any explicit --entry=URI=FILE flags. */
    sxml_cli_option_match first_entry = {0};
    size_t cli_entry_count = 0U;
    if (sxml_cli_arguments_find_option(
            invocation->arguments,
            (sxml_cli_option_lookup){.long_name = SXML_TEXT("entry"), .occurrence_index = 0},
            &first_entry) == SXML_STATUS_OK) {
        cli_entry_count = first_entry.occurrence_count;
    }
    for (size_t index = 0U; index < cli_entry_count; index += 1U) {
        sxml_cli_option_match match = {0};
        if (sxml_cli_arguments_find_option(
                invocation->arguments,
                (sxml_cli_option_lookup){.long_name = SXML_TEXT("entry"),
                                         .occurrence_index = index},
                &match) != SXML_STATUS_OK) {
            bundle_release_plan(&plan);
            return SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        const sxml_byte_view spec = match.value;
        const uint8_t *equals = memchr(spec.bytes, '=', spec.byte_count);
        if (equals == NULL || equals == spec.bytes ||
            (size_t)(equals - spec.bytes) + 1U >= spec.byte_count) {
            bundle_release_plan(&plan);
            return sxml_cli_invocation_report_usage_error(
                invocation, SXML_TEXT("--entry requires URI=FILE"));
        }
        const sxml_byte_view uri = {.bytes = spec.bytes,
                                    .byte_count = (size_t)(equals - spec.bytes)};
        const sxml_byte_view file_path = {
            .bytes = equals + 1,
            .byte_count = spec.byte_count - (size_t)(equals - spec.bytes) - 1U};
        bundle_source_item item = {0};
        if (bundle_copy_bytes(allocator, uri, &item.uri) != SXML_STATUS_OK ||
            bundle_copy_bytes(allocator, file_path, &item.file_path) != SXML_STATUS_OK) {
            bundle_release_source_item(allocator, &item);
            bundle_release_plan(&plan);
            return SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        item.kind = bundle_infer_kind(file_path);
        if (bundle_plan_append_item(&plan, &item) != SXML_STATUS_OK) {
            bundle_release_source_item(allocator, &item);
            bundle_release_plan(&plan);
            return SXML_CLI_EXIT_INTERNAL_ERROR;
        }
    }

    if (plan.item_count == 0U) {
        bundle_release_plan(&plan);
        return sxml_cli_invocation_report_usage_error(
            invocation,
            SXML_TEXT("specify a SOURCE (directory, fast.xml, or file) or --entry=URI=FILE"));
    }

    const bool use_exi =
        sxml_query_has_option(invocation, SXML_TEXT("exi")) || plan.manifest_sets_exi != 0U;
    const bool use_gzip = !sxml_query_has_option(invocation, SXML_TEXT("uncompressed")) &&
                          plan.manifest_sets_uncompressed == 0U;

    sxml_byte_view name = plan.name;
    sxml_byte_view cli_name = {0};
    if (bundle_find_option(invocation, SXML_TEXT("name"), &cli_name)) {
        name = cli_name;
    }

    sxml_byte_view base_uri = plan.base_uri;
    sxml_byte_view owned_default_base_uri = {0};
    sxml_byte_view cli_base_uri = {0};
    if (bundle_find_option(invocation, SXML_TEXT("base-uri"), &cli_base_uri)) {
        base_uri = cli_base_uri;
    } else if (base_uri.byte_count == 0U && has_source_positional && name.byte_count > 0U) {
        sxml_byte_view prefix = {0};
        if (bundle_join_views(
                &(bundle_join_request){.allocator = allocator,
                                       .left = SXML_TEXT("fast://"),
                                       .separator = name,
                                       .right = SXML_TEXT("/")},
                &prefix) != SXML_STATUS_OK) {
            bundle_release_plan(&plan);
            return SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        owned_default_base_uri = prefix;
        base_uri = owned_default_base_uri;
    }

    sxml_byte_view output_path = {0};
    sxml_byte_view owned_default_output = {0};
    bool has_output = bundle_find_option(invocation, SXML_TEXT("output"), &output_path);
    if (!has_output && has_source_positional && name.byte_count > 0U) {
        sxml_byte_view extension = SXML_TEXT("");
        if (format_is_fast) {
            extension = SXML_TEXT(".fast");
        } else if (format_is_c || format_is_c_app) {
            extension = SXML_TEXT(".c");
        } else if (format_is_exe) {
#if defined(_WIN32)
            extension = SXML_TEXT(".exe");
#else
            extension = SXML_TEXT("");
#endif
        }
        if (bundle_join_views(
                &(bundle_join_request){.allocator = allocator,
                                       .left = name,
                                       .separator = SXML_TEXT(""),
                                       .right = extension},
                &owned_default_output) != SXML_STATUS_OK) {
            sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
            bundle_release_plan(&plan);
            return SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        output_path = owned_default_output;
        has_output = true;
    }
    if (format_is_exe && (!has_output || output_path.byte_count == 0U ||
                          bundle_views_equal(output_path, SXML_TEXT("-")))) {
        sxml_allocator_release(allocator, (void *)owned_default_output.bytes);
        sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
        bundle_release_plan(&plan);
        return sxml_cli_invocation_report_usage_error(
            invocation, SXML_TEXT("--format=exe requires --output=FILE or a SOURCE path"));
    }
    if (format_is_exe && invocation->file_system.operations != NULL &&
        invocation->file_system.operations->describe != NULL) {
        sxml_file_description out_description = {.file_kind = SXML_FILE_KIND_NONE};
        (void)invocation->file_system.operations->describe(invocation->file_system.state,
                                                           output_path, &out_description);
        if (out_description.file_kind == SXML_FILE_KIND_DIRECTORY) {
            const sxml_cli_exit_code dir_error = bundle_report_error(
                invocation, output_path, SXML_TEXT("is a directory (pass --output=FILE)"));
            sxml_allocator_release(allocator, (void *)owned_default_output.bytes);
            sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
            bundle_release_plan(&plan);
            return dir_error;
        }
    }

    const size_t entry_count = plan.item_count;
    void *entries_memory = NULL;
    if (sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = entry_count * sizeof(prepared_bundle_entry),
                                      .alignment = alignof(prepared_bundle_entry)},
            &entries_memory) != SXML_STATUS_OK) {
        sxml_allocator_release(allocator, (void *)owned_default_output.bytes);
        sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
        bundle_release_plan(&plan);
        return SXML_CLI_EXIT_INTERNAL_ERROR;
    }
    prepared_bundle_entry *entries = entries_memory;
    memset(entries, 0, entry_count * sizeof *entries);

    size_t filled = 0U;
    for (size_t index = 0U; index < entry_count; index += 1U) {
        const bundle_source_item *item = &plan.items[index];
        sxml_byte_view file_bytes = {0};
        if (sxml_cli_file_reader_read(
                invocation->file_reader,
                &(sxml_cli_file_read_request){.allocator = allocator, .path = item->file_path},
                &file_bytes) != SXML_STATUS_OK) {
            release_prepared_entries(allocator, entries, filled);
            (void)bundle_report_error(invocation, item->file_path, SXML_TEXT("cannot read"));
            sxml_allocator_release(allocator, (void *)owned_default_output.bytes);
            sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
            bundle_release_plan(&plan);
            return SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
        }
        const sxml_bundle_entry_kind kind =
            (item->has_explicit_kind != 0U && item->kind != SXML_BUNDLE_ENTRY_KIND_NONE)
                ? item->kind
                : bundle_infer_kind(item->file_path);
        const sxml_program_language prog_lang = bundle_language_for_kind(kind);
        sxml_byte_view archive_suffix = SXML_TEXT("");
        sxml_bundle_entry_encoding encoding = SXML_BUNDLE_ENTRY_ENCODING_RAW;
        if (item->has_explicit_encoding != 0U) {
            encoding = item->encoding;
            if (encoding == SXML_BUNDLE_ENTRY_ENCODING_SXMLC) {
                archive_suffix = SXML_TEXT(".sxmlc");
            } else if (encoding == SXML_BUNDLE_ENTRY_ENCODING_EXI) {
                archive_suffix = SXML_TEXT(".exi");
            }
        } else if (prog_lang != SXML_PROGRAM_LANGUAGE_NONE) {
            archive_suffix = SXML_TEXT(".sxmlc");
            encoding = SXML_BUNDLE_ENTRY_ENCODING_SXMLC;
        } else if (kind == SXML_BUNDLE_ENTRY_KIND_XML &&
                   (use_exi || bundle_ends_with_ci(item->file_path, SXML_TEXT(".exi")))) {
            archive_suffix = SXML_TEXT(".exi");
            encoding = SXML_BUNDLE_ENTRY_ENCODING_EXI;
        }
        sxml_byte_view archive_path = {0};
        if (allocate_archive_path(
                &(archive_path_request){
                    .allocator = allocator, .uri = item->uri, .suffix = archive_suffix},
                &archive_path) != SXML_STATUS_OK) {
            sxml_allocator_release(allocator, (void *)file_bytes.bytes);
            release_prepared_entries(allocator, entries, filled);
            sxml_allocator_release(allocator, (void *)owned_default_output.bytes);
            sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
            bundle_release_plan(&plan);
            return SXML_CLI_EXIT_INTERNAL_ERROR;
        }
        entries[filled] = (prepared_bundle_entry){
            .write_entry = {.path = archive_path,
                            .uri = item->uri,
                            .kind = kind,
                            .encoding = encoding,
                            .media_type = item->media_type,
                            .phase = item->phase,
                            .content = file_bytes},
            .source_file = item->file_path,
            .owns_path = true,
            .owns_content = true,
        };
        filled += 1U;
    }

    sxml_byte_view entrypoint = plan.entrypoint_uri;
    sxml_byte_view cli_entrypoint = {0};
    if (bundle_find_option(invocation, SXML_TEXT("entrypoint"), &cli_entrypoint)) {
        entrypoint = cli_entrypoint;
    }
    sxml_program_language entrypoint_language = plan.entrypoint_language;
    sxml_byte_view lang_option = {0};
    if (bundle_find_option(invocation, SXML_TEXT("language"), &lang_option)) {
        entrypoint_language = bundle_parse_language(lang_option);
    } else if (entrypoint.byte_count > 0U && entrypoint_language == SXML_PROGRAM_LANGUAGE_NONE) {
        for (size_t index = 0U; index < filled; index += 1U) {
            if (bundle_views_equal(entries[index].write_entry.uri, entrypoint)) {
                entrypoint_language = bundle_language_for_kind(entries[index].write_entry.kind);
                break;
            }
        }
    } else if (entrypoint.byte_count == 0U && has_source_positional) {
        bundle_entrypoint_choice derived = {0};
        bundle_derive_entrypoint(entries, filled, &derived);
        if (derived.match_count == 1U) {
            entrypoint = derived.uri;
            entrypoint_language = derived.language;
        } else if (derived.match_count > 1U) {
            release_prepared_entries(allocator, entries, filled);
            sxml_allocator_release(allocator, (void *)owned_default_output.bytes);
            sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
            bundle_release_plan(&plan);
            return sxml_cli_invocation_report_usage_error(
                invocation,
                SXML_TEXT("multiple runnable programs found; name one main.* or pass "
                          "--entrypoint=URI or add fast.xml"));
        }
    }

    sxml_query_run run;
    memset(&run, 0, sizeof run);
    run.invocation = invocation;
    run.command_name = SXML_TEXT("bundle");
    run.parameter_binding = SXML_PARAMETER_BINDING_NONE;
    run.skip_output_option = format_is_exe;
    run.default_output_path = owned_default_output;
    sxml_cli_exit_code exit_code = sxml_query_run_start(&run);
    if (exit_code != SXML_CLI_EXIT_SUCCESS) {
        release_prepared_entries(allocator, entries, filled);
        sxml_allocator_release(allocator, (void *)owned_default_output.bytes);
        sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
        bundle_release_plan(&plan);
        return sxml_query_run_finish(&run, exit_code);
    }

    sxml_error_record error_record = {0};
    for (size_t index = 0U; index < filled; index += 1U) {
        const sxml_status compile_status =
            compile_entry_payload(&run, &entries[index], &error_record);
        if (compile_status != SXML_STATUS_OK) {
            exit_code = sxml_query_run_fail(
                &run, &(sxml_query_failure){.source_name = entries[index].source_file,
                                            .error_record = &error_record,
                                            .status = compile_status});
            exit_code = sxml_query_run_finish(&run, exit_code);
            release_prepared_entries(allocator, entries, filled);
            sxml_allocator_release(allocator, (void *)owned_default_output.bytes);
            sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
            bundle_release_plan(&plan);
            return exit_code;
        }
    }

    void *write_entries_memory = NULL;
    if (sxml_allocator_allocate(
            allocator,
            (sxml_allocation_request){.byte_count = filled * sizeof(sxml_bundle_write_entry),
                                      .alignment = alignof(sxml_bundle_write_entry)},
            &write_entries_memory) != SXML_STATUS_OK) {
        exit_code = sxml_query_run_finish(&run, SXML_CLI_EXIT_INTERNAL_ERROR);
        release_prepared_entries(allocator, entries, filled);
        sxml_allocator_release(allocator, (void *)owned_default_output.bytes);
        sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
        bundle_release_plan(&plan);
        return exit_code;
    }
    sxml_bundle_write_entry *write_entries = write_entries_memory;
    for (size_t index = 0U; index < filled; index += 1U) {
        write_entries[index] = entries[index].write_entry;
    }

    const uint32_t required_features_mask = bundle_collect_required_features(entries, filled);
    sxml_byte_view required_feature_names[16];
    size_t required_feature_count = 0U;
    for (size_t feat_index = 0U;
         feat_index < sizeof(bundle_feature_specs) / sizeof(bundle_feature_specs[0]);
         feat_index += 1U) {
        if ((required_features_mask & (UINT32_C(1) << (uint32_t)feat_index)) != 0U) {
            required_feature_names[required_feature_count] =
                sxml_byte_view_from_c_string(bundle_feature_specs[feat_index].name);
            required_feature_count += 1U;
        }
    }

    if ((format_is_c_app || format_is_exe) && !embed_sxml &&
        entrypoint_language == SXML_PROGRAM_LANGUAGE_NONE) {
        sxml_allocator_release(allocator, write_entries);
        release_prepared_entries(allocator, entries, filled);
        sxml_allocator_release(allocator, (void *)owned_default_output.bytes);
        sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
        bundle_release_plan(&plan);
        (void)sxml_query_run_finish(&run, SXML_CLI_EXIT_USAGE_ERROR);
        return sxml_cli_invocation_report_usage_error(
            invocation, SXML_TEXT("--format=c-app/exe requires --entrypoint=URI"));
    }

    const bool needs_archive_buffer = format_is_c || format_is_c_app || format_is_exe;
    sxml_output_buffer *archive_buffer = NULL;
    sxml_output_stream target_stream = sxml_query_run_output_stream(&run);
    sxml_status write_status = SXML_STATUS_OK;
    if (needs_archive_buffer) {
        write_status = sxml_output_buffer_create(
            allocator, &(sxml_output_buffer_configuration){.allocator = allocator},
            &archive_buffer);
        if (write_status == SXML_STATUS_OK) {
            target_stream = sxml_output_buffer_as_output_stream(archive_buffer);
        }
    } else if (make_executable) {
        write_status = sxml_output_stream_write(target_stream, SXML_TEXT("#!/usr/bin/env sxml\n"));
    }
    if (write_status == SXML_STATUS_OK) {
        write_status = sxml_bundle_write(&(sxml_bundle_write_request){
            .allocator = allocator,
            .output_stream = target_stream,
            .compression = use_gzip ? SXML_BUNDLE_COMPRESSION_GZIP : SXML_BUNDLE_COMPRESSION_NONE,
            .name = name,
            .base_uri = base_uri,
            .entrypoint_uri = entrypoint,
            .entrypoint_language = entrypoint_language,
            .required_features = required_feature_names,
            .required_feature_count = required_feature_count,
            .entries = write_entries,
            .entry_count = filled});
    }

    sxml_byte_view symbol = SXML_TEXT("sxml_bundle_image");
    (void)bundle_find_option(invocation, SXML_TEXT("symbol"), &symbol);

    sxml_output_buffer *c_app_buffer = NULL;
    if (write_status == SXML_STATUS_OK && format_is_c) {
        write_status = sxml_program_image_write_c_source(
            &(sxml_program_c_source_request){
                .image_bytes = sxml_output_buffer_get_bytes(archive_buffer),
                .symbol_name = symbol},
            sxml_query_run_output_stream(&run));
    } else if (write_status == SXML_STATUS_OK && (format_is_c_app || format_is_exe)) {
        sxml_output_stream c_sink = sxml_query_run_output_stream(&run);
        if (format_is_exe) {
            write_status = sxml_output_buffer_create(
                allocator, &(sxml_output_buffer_configuration){.allocator = allocator},
                &c_app_buffer);
            if (write_status == SXML_STATUS_OK) {
                c_sink = sxml_output_buffer_as_output_stream(c_app_buffer);
            }
        }
        if (write_status == SXML_STATUS_OK) {
            const bundle_c_app_request app_request = {
                .archive_bytes = sxml_output_buffer_get_bytes(archive_buffer),
                .symbol_name = symbol,
                .entrypoint_language = entrypoint_language,
                .required_features_mask = required_features_mask,
                .embed_sxml = embed_sxml ? 1U : 0U,
            };
            write_status = embed_sxml ? write_c_app_full(&app_request, c_sink)
                                      : write_c_app_vm(&app_request, c_sink);
        }
    }

    sxml_cli_exit_code compile_exit = SXML_CLI_EXIT_SUCCESS;
    if (write_status == SXML_STATUS_OK && format_is_exe) {
        compile_exit = bundle_compile_executable(&(bundle_exe_compile_request){
            .invocation = invocation,
            .c_source_bytes = sxml_output_buffer_get_bytes(c_app_buffer),
            .output_path = output_path,
            .embed_sxml = embed_sxml ? 1U : 0U,
        });
    }
    sxml_output_buffer_destroy(c_app_buffer);
    sxml_output_buffer_destroy(archive_buffer);
    sxml_allocator_release(allocator, write_entries);
    release_prepared_entries(allocator, entries, filled);

    if (write_status != SXML_STATUS_OK) {
        exit_code = SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
    } else if (compile_exit != SXML_CLI_EXIT_SUCCESS) {
        exit_code = compile_exit;
    }
    exit_code = sxml_query_run_finish(&run, exit_code);
    if (exit_code == SXML_CLI_EXIT_SUCCESS && format_is_fast && make_executable && has_output &&
        !bundle_views_equal(output_path, SXML_TEXT("-")) &&
        invocation->process_runner.operations != NULL &&
        invocation->process_runner.operations->make_executable != NULL) {
        if (invocation->process_runner.operations->make_executable(
                invocation->process_runner.state, output_path) != SXML_STATUS_OK) {
            exit_code = SXML_CLI_EXIT_INPUT_OUTPUT_ERROR;
        }
    }
    sxml_allocator_release(allocator, (void *)owned_default_output.bytes);
    sxml_allocator_release(allocator, (void *)owned_default_base_uri.bytes);
    bundle_release_plan(&plan);
    return exit_code;
}

static sxml_cli_exit_code sxml_run_bundle_command(const sxml_cli_invocation *invocation) {
    const size_t positional_count = sxml_cli_arguments_positional_count(invocation->arguments);
    if (sxml_query_has_option(invocation, SXML_TEXT("inspect"))) {
        if (positional_count != 1U) {
            return sxml_cli_invocation_report_usage_error(
                invocation, SXML_TEXT("--inspect requires exactly one BUNDLE file"));
        }
        sxml_byte_view bundle_path = {0};
        (void)sxml_cli_arguments_get_positional(invocation->arguments, 0U, &bundle_path);
        return run_bundle_inspect(invocation, bundle_path);
    }
    if (positional_count >= 1U) {
        sxml_byte_view first = {0};
        (void)sxml_cli_arguments_get_positional(invocation->arguments, 0U, &first);
        if (bundle_views_equal(first, SXML_TEXT("inspect"))) {
            if (positional_count != 2U) {
                return sxml_cli_invocation_report_usage_error(
                    invocation, SXML_TEXT("`sxml bundle inspect` requires a BUNDLE file"));
            }
            sxml_byte_view bundle_path = {0};
            (void)sxml_cli_arguments_get_positional(invocation->arguments, 1U, &bundle_path);
            return run_bundle_inspect(invocation, bundle_path);
        }
    }
    return run_bundle_build(invocation);
}

const sxml_cli_command sxml_bundle_command = {
    .name = SXML_BYTE_VIEW_INITIALIZER("bundle"),
    .summary = SXML_BYTE_VIEW_INITIALIZER(
        "Package or inspect a multi-language SXML application bundle (.fast)"),
    .description = SXML_BYTE_VIEW_INITIALIZER(
        "Packages precompiled XPath, XQuery, XSLT, and Schematron programs\n"
        "alongside XML/EXI, JSON, text, and binary data into a self-contained\n"
        ".fast application bundle (compressed by default; pass --uncompressed\n"
        "for zero-copy mmap or C embedding).\n"
        "\n"
        "Pass a directory, a fast.xml manifest, or a single source file as\n"
        "SOURCE: a directory with fast.xml builds from that manifest, while a\n"
        "directory without one scans its files, derives fast://NAME/, picks\n"
        "main.*, index.*, or the lone runnable program as the entrypoint, and\n"
        "writes NAME.fast (or NAME for --format=exe) unless --output is\n"
        "given. Pass --executable for a #!/usr/bin/env sxml bundle, or\n"
        "--format=exe (optionally with --embed-sxml) for a native executable.\n"
        "\n"
        "Use `sxml bundle inspect BUNDLE [--format=text|json|xml]` to read\n"
        "only fast.xml from the front of the bundle without loading the rest\n"
        "of the payloads."),
    .options = sxml_bundle_options,
    .option_count = sizeof sxml_bundle_options / sizeof sxml_bundle_options[0],
    .positionals = sxml_bundle_positionals,
    .positional_count = sizeof sxml_bundle_positionals / sizeof sxml_bundle_positionals[0],
    .examples = {.texts = sxml_bundle_examples,
                 .text_count = sizeof sxml_bundle_examples / sizeof sxml_bundle_examples[0]},
    .run = sxml_run_bundle_command,
};
